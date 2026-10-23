// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/editor/powerprompt.h"
#include "app/gdifont.h"
#include <QAbstractButton>
#include <QApplication>
#include <QCursor>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLockFile>
#include <QPainter>
#include <QScreen>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QVariantAnimation>
#include <QWindow>

namespace xpl::editor {
namespace {
// (Smoothed or not by the size on the screen: `scale`, the widget's.)
QFont labelFont(const QString &family, int pixels, qreal scale, bool bold = false)
{
    QFont f(family); f.setPixelSize(pixels); f.setBold(bold); f.setKerning(false);
    return gdiFont(f, scale);
}
QPixmap pixmap(const QJsonObject &art, const QString &key)
{
    return QPixmap(QUrl(art.value(key).toString()).toLocalFile());
}
class Card : public QWidget
{
public:
    Card(const QJsonObject &art, QWidget *parent) : QWidget(parent), m_art(art) { setFixedSize(314, 200); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), Qt::black);
        p.setClipRect(1, 1, 312, 198);
        p.drawPixmap(1, 1, pixmap(m_art, QStringLiteral("background")));
        p.drawPixmap(265, 1, pixmap(m_art, QStringLiteral("flag")));
        p.setPen(Qt::white); p.setFont(labelFont(QStringLiteral("Franklin Gothic Medium"), 19, devicePixelRatioF()));
        p.drawText(QRect(12, 1, 243, 42), Qt::AlignVCenter, QStringLiteral("Turn off computer"));
    }
private:
    QJsonObject m_art;
};
class Button : public QAbstractButton
{
public:
    Button(const QJsonObject &art, const QString &name, const QString &label, QWidget *parent)
        : QAbstractButton(parent), m_art(art), m_name(name)
    {
        setText(label); setFocusPolicy(Qt::StrongFocus); setMouseTracking(true);
        setFixedSize(name == QLatin1String("cancel") ? QSize(60, 20) : QSize(75, 56));
    }
protected:
    void enterEvent(QEnterEvent *event) override { QAbstractButton::enterEvent(event); update(); }
    void leaveEvent(QEvent *event) override { QAbstractButton::leaveEvent(event); update(); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const bool cancel = m_name == QLatin1String("cancel");
        const QString state = !isEnabled() ? QStringLiteral("disabled") : isDown() ? QStringLiteral("pressed")
            : underMouse() ? QStringLiteral("hot") : QStringLiteral("normal");
        p.drawPixmap(cancel ? 0 : 21, 0, pixmap(m_art, m_name + QLatin1Char('-') + state));
        p.setFont(labelFont(QStringLiteral("Tahoma"), 11, devicePixelRatioF(), !cancel));
        p.setPen(cancel ? QColor(m_art.value(QStringLiteral("cancelText")).toString(QStringLiteral("black")))
                        : isEnabled() ? QColor(Qt::white) : QColor(QStringLiteral("#aca899")));
        p.drawText(cancel ? rect() : QRect(0, 38, width(), 15), Qt::AlignCenter | Qt::TextShowMnemonic, text());
        if (hasFocus()) {
            p.setPen(QPen(cancel ? Qt::black : Qt::white, 1, Qt::DotLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(cancel ? rect().adjusted(3, 3, -4, -4) : QRect(18, -1, 37, 34));
        }
    }
private:
    QJsonObject m_art;
    QString m_name;
};
}

PowerPrompt::PowerPrompt(const QJsonObject &art, const QStringList &capabilities, bool desktopOverlay, QWidget *parent)
    : QDialog(parent), m_desktop(desktopOverlay ? powerDesktopForPlatform() : nullptr),
      m_capabilities(capabilities), m_card(new Card(art, this))
{
    setWindowTitle(QStringLiteral("Turn off computer"));
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_OpaquePaintEvent);
    resize(m_card->size());
    auto add = [&](const char *name, const char *label, QPoint pos, const char *action) {
        auto *button = new Button(art, QLatin1String(name), QLatin1String(label), m_card);
        button->setObjectName(QLatin1String(name)); button->move(pos);
        button->setEnabled(m_capabilities.contains(QLatin1String(action)));
        connect(button, &QAbstractButton::clicked, this, [this, action] { select(QLatin1String(action)); });
        return button;
    };
    m_sleep = add("sleep", "&Stand By", QPoint(35, 82), "suspend");
    // The sleep action follows Shift, including when activated with the mouse.
    disconnect(m_sleep, nullptr, this, nullptr);
    connect(m_sleep, &QAbstractButton::clicked, this, [this] {
        select(m_capabilities.contains(QStringLiteral("hibernate")) && (m_shift || !m_capabilities.contains(QStringLiteral("suspend")))
                   ? QStringLiteral("hibernate") : QStringLiteral("suspend"));
    });
    auto *off = add("off", "T&urn Off", QPoint(121, 82), "shutdown");
    off->setToolTip(QStringLiteral("Ends your session and turns off the computer."));
    auto *restart = add("restart", "&Restart", QPoint(206, 82), "reboot");
    restart->setToolTip(QStringLiteral("Ends your session and restarts the computer."));
    auto *cancel = new Button(art, QStringLiteral("cancel"), QStringLiteral("Cancel"), m_card);
    cancel->setObjectName(QStringLiteral("cancel")); cancel->move(243, 168);
    connect(cancel, &QAbstractButton::clicked, this, &QDialog::reject);
    setTabOrder(m_sleep, off); setTabOrder(off, restart); setTabOrder(restart, cancel);
    cancel->setFocus();
    updateSleep(false);
    qApp->installEventFilter(this);
}
PowerPrompt::~PowerPrompt() { qApp->removeEventFilter(this); if (m_desktop) m_desktop->releaseInput(); }

bool PowerPrompt::prepareDesktop(QString *error)
{
    if (!m_desktop) return true;
    if (!m_desktop->prepare(this, error)) return false;
    const QRect area = m_desktop->dialogScreen();
    m_card->move(area.center() - QPoint(m_card->width() / 2, m_card->height() / 2));
    return true;
}
void powerTiming(const char *what);
void PowerPrompt::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    powerTiming("shown");
    if (!m_desktop) return;
    QTimer::singleShot(0, this, [this] {
        if (!isVisible()) return;
        if (!m_desktop->acquireInput()) {
            QTextStream(stderr) << "xplasma: couldn't acquire desktop input; closing the power dialog\n";
            reject(); return;
        }
        auto *fade = new QVariantAnimation(this);
        fade->setStartValue(0.0); fade->setEndValue(1.0); fade->setDuration(900);
        connect(fade, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) { m_fade = value.toReal(); update(); });
        fade->start(QAbstractAnimation::DeleteWhenStopped);
    });
}
void PowerPrompt::paintEvent(QPaintEvent *)
{
    QPainter painter(this); painter.fillRect(rect(), Qt::black);
    if (m_desktop) m_desktop->paint(painter, m_fade);
}
void PowerPrompt::done(int result)
{
    if (m_desktop) m_desktop->releaseInput();
    hide(); QDialog::done(result);
}
void PowerPrompt::select(const QString &action)
{
    if (!m_capabilities.contains(action)) return;
    m_action = action; accept();
}
void PowerPrompt::updateSleep(bool shift)
{
    m_shift = shift;
    const bool hibernate = m_capabilities.contains(QStringLiteral("hibernate")) && (shift || !m_capabilities.contains(QStringLiteral("suspend")));
    m_sleep->setText(hibernate ? QStringLiteral("&Hibernate") : QStringLiteral("&Stand By"));
    m_sleep->setEnabled(m_capabilities.contains(QStringLiteral("hibernate")) || m_capabilities.contains(QStringLiteral("suspend")));
    m_sleep->setToolTip(hibernate ? QStringLiteral("Saves your session to disk and turns off the computer.")
        : QStringLiteral("Keeps your session in memory while the computer uses less power.")
            + (m_capabilities.contains(QStringLiteral("hibernate")) ? QStringLiteral("\n\nTo hibernate instead, hold down the Shift key.") : QString()));
}
bool PowerPrompt::eventFilter(QObject *object, QEvent *event)
{
    if (!isVisible()) return QDialog::eventFilter(object, event);
    if (object == this && event->type() == QEvent::WindowDeactivate) updateSleep(false);
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
        auto *key = static_cast<QKeyEvent *>(event);
        const bool press = event->type() == QEvent::KeyPress;
        if (key->key() == Qt::Key_Shift) { updateSleep(press); return true; }
        if (press && !key->isAutoRepeat()) {
            if (key->key() == Qt::Key_Escape) { reject(); return true; }
            if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
                if (auto *button = qobject_cast<QAbstractButton *>(focusWidget())) button->click();
                return true;
            }
            if (key->key() == Qt::Key_Left || key->key() == Qt::Key_Right) {
                focusNextPrevChild(key->key() == Qt::Key_Right); return true;
            }
            if (!(key->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) {
                if (key->key() == Qt::Key_U) { select(QStringLiteral("shutdown")); return true; }
                if (key->key() == Qt::Key_R) { select(QStringLiteral("reboot")); return true; }
                if (key->key() == Qt::Key_S && m_sleep->text() == QLatin1String("&Stand By")) { select(QStringLiteral("suspend")); return true; }
                if (key->key() == Qt::Key_H && m_sleep->text() == QLatin1String("&Hibernate")) { select(QStringLiteral("hibernate")); return true; }
            }
        }
    }
    return QDialog::eventFilter(object, event);
}
// XPLASMA_POWER_TIMING set: when each step happens, on stderr (milliseconds
// since the epoch, to line up with whatever started the chooser).
void powerTiming(const char *what)
{
    if (qEnvironmentVariableIsSet("XPLASMA_POWER_TIMING"))
        QTextStream(stderr) << QDateTime::currentMSecsSinceEpoch() << " power: " << what << Qt::endl;
}
int runPowerPrompt(const QString &themeFile, const QStringList &capabilities)
{
    powerTiming("started");
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + QStringLiteral("/xplasma-power.lock"));
    if (!lock.tryLock(0)) return 3;
    QFile file(themeFile);
    if (!file.open(QIODevice::ReadOnly)) return 2;
    const auto art = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("powerDialog")).toObject();
    if (art.isEmpty()) return 2;
    for (auto it = art.begin(); it != art.end(); ++it)
        if (it.key() != QLatin1String("cancelText") && pixmap(art, it.key()).isNull()) return 2;
    auto dialog = std::make_unique<PowerPrompt>(art, capabilities, true);
    powerTiming("art loaded");
    QString error;
    const bool prepared = dialog->prepareDesktop(&error);
    powerTiming("desktop captured");
    if (!prepared) {
        // Without the desktop behind it (no layer-shell plugin, a screenshot
        // refused...): the chooser on its own, never nothing.
        QTextStream(stderr) << error << " -- the chooser without the desktop effect\n";
        dialog = std::make_unique<PowerPrompt>(art, capabilities, false);
    }
    if (dialog->exec() == QDialog::Accepted) QTextStream(stdout) << dialog->selectedAction() << Qt::endl;
    return 0;
}
}
