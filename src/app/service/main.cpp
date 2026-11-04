// SPDX-License-Identifier: GPL-3.0-or-later
// xplasma-service: what XPlasma looks after through the session, started at
// login (its autostart entry), one per session.
//
//   xplasma-service
//
// XP's text, kept to the display's scale. KWin saves its screens' setup
// (kwinoutputconfig.json) whenever it changes -- a scale chosen, a screen
// plugged in -- and the text rules (xptext.h) are written again for the
// scale then, so programs started from then on draw right. Programs already
// running read fontconfig's rules once, when they start: for the shell's
// (the taskbar's, the Start menu's) XPlasma offers to restart Plasma, and
// takes the offer back if the scale goes back to the one the shell has.
// Also once at the start, for screens changed while no one was logged in.
// The scale is KWin's (xptext::displayScale), the same on every platform.
//
// And XP's text rules kept last in the user's fonts.conf (xptext::keepLast),
// as KDE rewrites it with its own blocks after them -- its font installer,
// its Fonts settings. Programs started from then on draw right.
#include "app/paths.h"
#include "app/session.h"
#include "app/state.h"
#include "app/xptext.h"

#include <QApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QLockFile>
#include <QMessageBox>
#include <QPointer>
#include <QStandardPaths>
#include <QTimer>

using namespace xpl;

namespace {

double textScale(const State &state)
{
    return state.settings.value(QStringLiteral("xpTextScale")).toDouble(1.0);
}

class ScaleWatch : public QObject
{
public:
    ScaleWatch()
        : m_config(paths::config() + QLatin1String("/kwinoutputconfig.json"))
        , m_shellScale(textScale(State::load()))   // (what the shell started with)
    {
        // (KWin writes it in one go, then may again as the screens settle.)
        m_settle.setSingleShot(true);
        m_settle.setInterval(1000);
        connect(&m_settle, &QTimer::timeout, this, &ScaleWatch::check);
        // KWin replaces the file, which ends a watch on it: its folder is
        // watched too, and the file's time tells its changes from the rest.
        m_watcher.addPath(paths::config());
        if (QFileInfo::exists(m_config))
            m_watcher.addPath(m_config);
        m_seen = QFileInfo(m_config).lastModified();
        connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &ScaleWatch::changed);
        connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &ScaleWatch::changed);
        check();
    }

private:
    void changed()
    {
        if (QFileInfo::exists(m_config) && !m_watcher.files().contains(m_config))
            m_watcher.addPath(m_config);
        const QDateTime now = QFileInfo(m_config).lastModified();
        if (now != m_seen) {
            m_seen = now;
            m_settle.start();
        }
    }

    void check()
    {
        State state = State::load();
        LiveSession session;
        if (xptext::refresh(session, state))
            state.save();
        const double scale = textScale(state);
        if (qFuzzyCompare(scale, m_shellScale)) {
            m_declined = 0;
            withdraw();
        } else if (!m_box && !qFuzzyCompare(scale, m_declined)) {
            offer(scale);
        }
    }

    // One box at a time: a later change finds it open and leaves it.
    void offer(double scale)
    {
        m_box = new QMessageBox(QMessageBox::NoIcon, QStringLiteral("XPlasma"),
                                QStringLiteral("XPlasma detected a change in display scale. Would you like to restart Plasma to apply the new "
                                               "font rendering configuration?"),
                                QMessageBox::Yes | QMessageBox::No);
        m_box->setDefaultButton(QMessageBox::Yes);
        m_box->setAttribute(Qt::WA_DeleteOnClose);
        connect(m_box, &QMessageBox::finished, this, [this, scale](int result) {
            if (result != QMessageBox::Yes) {
                m_declined = scale;   // (not asked again for this one)
                return;
            }
            LiveSession session;
            session.restartPlasmaShell();
            m_shellScale = scale;
        });
        m_box->show();
    }

    // The scale back to the shell's: nothing to restart for.
    void withdraw()
    {
        if (!m_box)
            return;
        m_box->disconnect(this);
        m_box->close();
    }

    QString m_config;
    QFileSystemWatcher m_watcher;
    QTimer m_settle;
    QDateTime m_seen;
    double m_shellScale;
    double m_declined = 0;
    QPointer<QMessageBox> m_box;
};

// fonts.conf, as it changes; once at the start too, for changes made while
// no one was logged in.
class FontsConfWatch : public QObject
{
public:
    FontsConfWatch()
        : m_folder(paths::config() + QLatin1String("/fontconfig"))
        , m_file(m_folder + QLatin1String("/fonts.conf"))
        , m_seen(QFileInfo(m_file).lastModified())
    {
        m_settle.setSingleShot(true);
        m_settle.setInterval(1000);
        connect(&m_settle, &QTimer::timeout, this, [] { xptext::keepLast(); });
        // Replaced as it's saved, as KWin's file is: its folder watched too,
        // and ~/.config for a fontconfig folder made later.
        m_watcher.addPath(paths::config());
        watch();
        connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &FontsConfWatch::changed);
        connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &FontsConfWatch::changed);
        xptext::keepLast();
    }

private:
    void watch()
    {
        if (QFileInfo::exists(m_folder) && !m_watcher.directories().contains(m_folder))
            m_watcher.addPath(m_folder);
        if (QFileInfo::exists(m_file) && !m_watcher.files().contains(m_file))
            m_watcher.addPath(m_file);
    }

    void changed()
    {
        watch();
        const QDateTime now = QFileInfo(m_file).lastModified();
        if (now != m_seen) {
            m_seen = now;
            m_settle.start();
        }
    }

    QString m_folder, m_file;
    QFileSystemWatcher m_watcher;
    QTimer m_settle;
    QDateTime m_seen;
};

} // namespace

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("xplasma-service"));
    QApplication::setApplicationDisplayName(QStringLiteral("XPlasma"));
    // (KWin knows its windows by it -- apply's rule keeps them on top -- and
    // the taskbar and the portal find its icon and name through it.)
    QApplication::setDesktopFileName(QStringLiteral("fyi.hotsocket.xplasma.service"));
    QApplication::setQuitOnLastWindowClosed(false);
    // (One per session: started again, by hand or by a second login item,
    // it leaves the running one to it.)
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + QLatin1String("/xplasma-service.lock"));
    if (!lock.tryLock(0))
        return 0;
    ScaleWatch scale;
    FontsConfWatch fonts;
    return app.exec();
}
