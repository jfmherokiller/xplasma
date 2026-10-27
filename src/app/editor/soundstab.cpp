// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/editor/soundstab.h"

#include "app/media.h"
#include "app/session.h"
#include "app/state.h"

#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace xpl::editor {

namespace {

const QString kNone = QStringLiteral("(None)");
constexpr int kSoundRole = Qt::UserRole;   // a sound's value in the scheme (media name or path)
constexpr int kEventRole = Qt::UserRole;   // an event's key

// GDI's MulDiv: a * b / c, rounded.
int mulDiv(int a, int b, int c)
{
    return int((qint64(a) * b + (a * b >= 0 ? c / 2 : -c / 2)) / c);
}

// One of mmsys.cpl's 1-bit button bitmaps (play, stop): its black, on
// nothing.
QIcon glyph(int id)
{
    const auto bmp = media::bitmap(QStringLiteral("mmsys.cpl"), id);
    if (!bmp)
        return QIcon();
    QImage im = bmp->convertToFormat(QImage::Format_ARGB32);
    QRect ink;
    for (int y = 0; y < im.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(im.scanLine(y));
        for (int x = 0; x < im.width(); ++x)
            if (qGray(line[x]) > 128)
                line[x] = 0;
            else
                ink |= QRect(x, y, 1, 1);
    }
    // XP's bitmap includes button padding. Keep just the glyph so a
    // compact button can draw it at its original pixel size.
    return QIcon(QPixmap::fromImage(ink.isEmpty() ? im : im.copy(ink)));
}

QIcon icon16(const QString &file, int group)
{
    const auto im = media::icon(file, group, 16);
    return im ? QIcon(QPixmap::fromImage(*im)) : QIcon();
}

// A sound's name in the lists: a media sound's own, a file's name.
QString soundLabel(const QString &sound)
{
    return QFileInfo(sound).isAbsolute() ? QFileInfo(sound).fileName() : sound;
}

// A player for a sound file: PipeWire's, PulseAudio's, ALSA's.
QStringList availablePlayers()
{
    QStringList players;
    for (const char *p : {"pw-play", "paplay", "aplay"})
        if (const QString exe = QStandardPaths::findExecutable(QLatin1String(p)); !exe.isEmpty())
            players << exe;
    return players;
}

// XP's Save Scheme As: "Save this sound scheme as:", a name, OK, Cancel.
QString askName(QWidget *parent, const QString &suggested)
{
    QDialog d(parent);
    d.setWindowTitle(QStringLiteral("Save Scheme As"));
    auto *layout = new QVBoxLayout(&d);
    auto *label = new QLabel(QStringLiteral("&Save this sound scheme as:"));
    layout->addWidget(label);
    auto *edit = new QLineEdit(suggested);
    edit->selectAll();
    label->setBuddy(edit);
    layout->addWidget(edit);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    d.setFixedWidth(QFontMetrics(d.font()).averageCharWidth() * 58);
    return d.exec() == QDialog::Accepted ? edit->text().trimmed() : QString();
}

} // namespace

SoundsTab::SoundsTab(QWidget *parent)
    : QWidget(parent)
{
    m_playIcon = glyph(4608);
    m_stopIcon = glyph(4609);
    m_speaker = icon16(QStringLiteral("mmsys.cpl"), 4354);
    build();

    // What's applied -- or, the first time, XP's own, ready to apply (as the
    // first look applied would anyway); turned off, No Sounds.
    State state = State::load();
    // (Schemes an earlier XPlasma kept in its state: folders of their own now.)
    if (!sounds::moveSavedSchemes(state).isEmpty())
        state.save();
    m_saved = sounds::savedSchemes();
    m_applied = sounds::applied(state);
    m_off = !m_applied && !sounds::wantedWithLook(state);
    m_scheme = m_applied ? *m_applied : m_off ? sounds::Scheme{QLatin1String(sounds::kNoSounds), {}} : sounds::defaultScheme();
    for (const QString &sound : std::as_const(m_scheme.sounds))
        if (QFileInfo(sound).isAbsolute() && !m_browsed.contains(sound))
            m_browsed << sound;
    fillSchemes();
    fillSounds();
    showEvents();
    eventPicked();
}

SoundsTab::~SoundsTab()
{
    stop();
}

QRect SoundsTab::du(int x, int y, int w, int h) const
{
    // The dialog's base units, as GDI works them out for its font.
    const QFontMetrics fm(font());
    const int cx = (fm.horizontalAdvance(QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz")) / 26 + 1) / 2;
    const int cy = fm.height();
    return QRect(mulDiv(x, cx, 4), mulDiv(y, cy, 8), mulDiv(w, cx, 4), mulDiv(h, cy, 8));
}

void SoundsTab::build()
{
    // mmsys.cpl's dialog 4876, "Events Schemes": its words and its order,
    // laid out to the tab's width like the other tabs (XP's own was a fixed
    // 227 x 218 dialog units).
    auto *layout = new QVBoxLayout(this);
    auto wrappedLabel = [](const QString &text) {
        auto *l = new QLabel(text);
        l->setWordWrap(true);
        return l;
    };
    // (XP's buttons: 50 dialog units wide, at least)
    auto sized = [this](QPushButton *b) {
        b->setMinimumWidth(qMax(b->sizeHint().width(), du(0, 0, 50, 14).width()));
        return b;
    };
    layout->addWidget(wrappedLabel(QStringLiteral("A sound scheme is a set of sounds applied to events in Windows and programs. "
                                                  "You can select an existing scheme or save one you have modified.")));
    layout->addSpacing(du(0, 0, 0, 5).height());
    auto *schemeLabel = new QLabel(QStringLiteral("Sound s&cheme:"));
    layout->addWidget(schemeLabel);
    m_schemes = new QComboBox;
    layout->addWidget(m_schemes);
    schemeLabel->setBuddy(m_schemes);
    auto *schemeButtons = new QHBoxLayout;
    schemeButtons->addStretch(1);
    m_saveAs = sized(new QPushButton(QStringLiteral("Sav&e As...")));
    m_delete = sized(new QPushButton(QStringLiteral("&Delete")));
    schemeButtons->addWidget(m_saveAs);
    schemeButtons->addWidget(m_delete);
    layout->addLayout(schemeButtons);
    layout->addSpacing(du(0, 0, 0, 5).height());
    layout->addWidget(wrappedLabel(QStringLiteral("To change sounds, click a program event in the following list and then select a "
                                                  "sound to apply. You can save the changes as a new sound scheme.")));
    auto *eventsLabel = new QLabel(QStringLiteral("&Program events:"));
    layout->addWidget(eventsLabel);
    m_events = new QTreeWidget;
    m_events->setHeaderHidden(true);
    m_events->setRootIsDecorated(false);   // (XP's has no lines or buttons)
    m_events->setItemsExpandable(false);
    m_events->setIconSize(QSize(16, 16));
    m_events->setIndentation(19);
    // (as tall as the dialog lets it be; at least XP's 62 dialog units)
    m_events->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    m_events->setMinimumHeight(du(0, 0, 0, 62).height());
    layout->addWidget(m_events, 1);
    eventsLabel->setBuddy(m_events);
    m_soundsLabel = new QLabel(QStringLiteral("&Sounds:"));
    layout->addWidget(m_soundsLabel);
    auto *soundRow = new QHBoxLayout;
    m_sounds = new QComboBox;
    m_sounds->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_sounds->setMinimumContentsLength(1);
    soundRow->addWidget(m_sounds, 1);
    m_soundsLabel->setBuddy(m_sounds);
    m_play = new QPushButton;
    m_play->setObjectName(QStringLiteral("soundPreview"));
    m_play->setAccessibleName(QStringLiteral("Play sound"));
    m_play->setToolTip(QStringLiteral("Play and Stop Toggle"));
    m_play->setIcon(m_playIcon);
    m_play->setIconSize(QSize(16, 16));
    m_play->setFixedSize(du(0, 0, 15, 14).width(), m_sounds->sizeHint().height());
    soundRow->addWidget(m_play);
    m_browse = sized(new QPushButton(QStringLiteral("&Browse...")));
    soundRow->addWidget(m_browse);
    layout->addLayout(soundRow);

    connect(m_schemes, &QComboBox::activated, this, &SoundsTab::schemePicked);
    connect(m_saveAs, &QPushButton::clicked, this, &SoundsTab::saveAs);
    connect(m_delete, &QPushButton::clicked, this, &SoundsTab::deleteScheme);
    connect(m_events, &QTreeWidget::currentItemChanged, this, &SoundsTab::eventPicked);
    connect(m_sounds, &QComboBox::activated, this, &SoundsTab::soundPicked);
    connect(m_play, &QPushButton::clicked, this, [this] {
        if (m_player)
            stop();
        else
            play();
    });
    connect(m_browse, &QPushButton::clicked, this, [this] {
        const QString event = currentEvent();
        const QString label = m_events->currentItem() ? m_events->currentItem()->text(0) : QString();
        const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("Browse for %1 sound").arg(label), QDir::homePath(),
                                                          QStringLiteral("Sounds (*.wav *.ogg *.oga)"));
        if (event.isEmpty() || file.isEmpty())
            return;
        if (!m_browsed.contains(file))
            m_browsed << file;
        m_scheme.sounds.insert(event, file);
        fillSounds();
        fillSchemes();
        showEvents();
        eventPicked();
        updateApply();
    });
}

QList<sounds::Scheme> SoundsTab::allSchemes() const
{
    return sounds::builtinSchemes() + m_saved;
}

std::optional<sounds::Scheme> SoundsTab::named(const QString &name) const
{
    for (const sounds::Scheme &s : allSchemes())
        if (s.name == name)
            return s;
    return std::nullopt;
}

bool SoundsTab::modified() const
{
    const auto s = named(m_scheme.name);
    return !s || s->sounds != m_scheme.sounds;
}

void SoundsTab::fillSchemes()
{
    // (sorted, as XP's list is)
    m_loading = true;
    m_schemes->clear();
    QStringList names;
    for (const sounds::Scheme &s : allSchemes())
        names << s.name;
    const QString shown = modified() ? QStringLiteral("%1 (modified)").arg(m_scheme.name) : m_scheme.name;
    if (!names.contains(shown))
        names << shown;
    names.sort(Qt::CaseInsensitive);
    m_schemes->addItems(names);
    m_schemes->setCurrentText(shown);
    m_delete->setEnabled(!modified() && !(m_scheme.name == QLatin1String(sounds::kDefaultScheme) || m_scheme.name == QLatin1String(sounds::kNoSounds)));
    m_loading = false;
}

void SoundsTab::schemePicked(int index)
{
    if (m_loading)
        return;
    const QString name = m_schemes->itemText(index);
    const auto s = named(name);
    if (!s || (s->name == m_scheme.name && !modified()))
        return;
    if (modified()) {
        // XP's question, before the changes are lost.
        const auto answer = QMessageBox::question(this, QStringLiteral("Save previous scheme"),
                                                  QStringLiteral("If you choose a new scheme, your previous scheme will be lost because you did not "
                                                                 "save it. Do you want to save the previous scheme?"),
                                                  QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
        if (answer == QMessageBox::Cancel) {
            fillSchemes();
            return;
        }
        if (answer == QMessageBox::Yes) {
            const sounds::Scheme picked = *s;
            saveAs();
            if (modified()) {   // (the save was cancelled)
                fillSchemes();
                return;
            }
            m_scheme = picked;
        } else {
            m_scheme = *s;
        }
    } else {
        m_scheme = *s;
    }
    fillSchemes();
    fillSounds();
    showEvents();
    eventPicked();
    updateApply();
}

void SoundsTab::showEvents()
{
    const QString current = currentEvent();
    const QSignalBlocker block(m_events);
    m_events->clear();
    QTreeWidgetItem *group = nullptr;
    QTreeWidgetItem *select = nullptr;
    for (const sounds::Event &e : sounds::events()) {
        if (!group || group->text(0) != e.program) {
            group = new QTreeWidgetItem(m_events, {e.program});
            group->setIcon(0, e.program == QLatin1String("Windows")
                                  ? QIcon(QPixmap::fromImage(media::bitmap(QStringLiteral("mmsys.cpl"), 4625).value_or(QImage())
                                                                 .scaled(16, 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)))
                                  : icon16(QStringLiteral("explorer.exe"), 100));
            group->setFlags(Qt::ItemIsEnabled);
            group->setExpanded(true);
        }
        auto *item = new QTreeWidgetItem(group, {e.label});
        item->setData(0, kEventRole, e.key);
        if (m_scheme.sounds.contains(e.key))
            item->setIcon(0, m_speaker);
        else {
            QPixmap blank(16, 16);
            blank.fill(Qt::transparent);
            item->setIcon(0, QIcon(blank));
        }
        if (e.key == current)
            select = item;
    }
    m_events->expandAll();
    if (select)
        m_events->setCurrentItem(select);
}

QString SoundsTab::currentEvent() const
{
    const QTreeWidgetItem *item = m_events->currentItem();
    return item ? item->data(0, kEventRole).toString() : QString();
}

void SoundsTab::fillSounds()
{
    const QSignalBlocker block(m_sounds);
    m_sounds->clear();
    m_sounds->addItem(kNone, QString());
    QStringList all = sounds::mediaSounds();
    for (const QString &f : std::as_const(m_browsed))
        all << f;
    std::sort(all.begin(), all.end(), [](const QString &a, const QString &b) { return soundLabel(a).compare(soundLabel(b), Qt::CaseInsensitive) < 0; });
    for (const QString &s : std::as_const(all)) {
        m_sounds->addItem(soundLabel(s), s);
        if (QFileInfo(s).isAbsolute())
            m_sounds->setItemData(m_sounds->count() - 1, s, Qt::ToolTipRole);
    }
}

void SoundsTab::eventPicked()
{
    stop();
    const QString event = currentEvent();
    // (nothing to set until an event is picked, as XP's)
    for (QWidget *w : std::initializer_list<QWidget *>{m_soundsLabel, m_sounds, m_browse})
        w->setEnabled(!event.isEmpty());
    const QSignalBlocker block(m_sounds);
    const QString sound = m_scheme.sounds.value(event);
    const int at = event.isEmpty() ? -1 : m_sounds->findData(sound);
    m_sounds->setCurrentIndex(at);
    m_play->setEnabled(!event.isEmpty() && !sound.isEmpty());
}

void SoundsTab::soundPicked(int index)
{
    const QString event = currentEvent();
    if (event.isEmpty())
        return;
    stop();
    const QString sound = m_sounds->itemData(index, kSoundRole).toString();
    if (sound == m_scheme.sounds.value(event))
        return;
    if (sound.isEmpty())
        m_scheme.sounds.remove(event);
    else
        m_scheme.sounds.insert(event, sound);
    fillSchemes();
    showEvents();
    m_play->setEnabled(!sound.isEmpty());
    updateApply();
}

void SoundsTab::play()
{
    const QString sound = m_scheme.sounds.value(currentEvent());
    if (sound.isEmpty())
        return;
    QString error;
    const QString file = sounds::soundFile(sound, &error);
    if (file.isEmpty()) {
        QMessageBox::warning(this, window()->windowTitle(), error);
        return;
    }
    m_players = availablePlayers();
    m_playErrors.clear();
    m_playFile = file;
    startPlayer();
}

void SoundsTab::startPlayer()
{
    if (m_players.isEmpty()) {
        const QString reason = m_playErrors.isEmpty()
            ? QStringLiteral("No sound player is installed (pw-play, paplay or aplay).")
            : m_playErrors.join(QLatin1Char('\n'));
        QMessageBox::warning(this, window()->windowTitle(),
                             QStringLiteral("Cannot play %1.\n\n%2").arg(QFileInfo(m_playFile).fileName(), reason));
        return;
    }
    const QString program = m_players.takeFirst();
    m_player = new QProcess(this);
    QProcess *player = m_player;
    // An installed player may have no running audio server. Try the next
    // backend on failure; keep the stop button working throughout.
    const auto failed = [this, player, program](const QString &reason) {
        if (m_player != player)
            return;
        m_playErrors << QStringLiteral("%1: %2").arg(QFileInfo(program).fileName(), reason);
        stop();
        startPlayer();
    };
    connect(player, &QProcess::errorOccurred, this, [player, failed](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            failed(player->errorString());
    });
    connect(player, &QProcess::finished, this, [this, player, failed](int code, QProcess::ExitStatus status) {
        if (status == QProcess::NormalExit && code == 0) {
            stop();
            return;
        }
        QString reason = QString::fromLocal8Bit(player->readAllStandardError()).trimmed();
        if (reason.isEmpty())
            reason = status == QProcess::CrashExit ? QStringLiteral("Player crashed.") : QStringLiteral("Player exited with code %1.").arg(code);
        failed(reason);
    });
    m_play->setIcon(m_stopIcon);
    m_play->setAccessibleName(QStringLiteral("Stop sound"));
    player->start(program, {m_playFile});
}

void SoundsTab::stop()
{
    if (!m_player)
        return;
    QProcess *p = m_player;
    m_player = nullptr;
    p->disconnect(this);
    if (p->state() != QProcess::NotRunning) {
        p->kill();
        p->waitForFinished(1000);
    }
    p->deleteLater();
    if (m_play) {
        m_play->setIcon(m_playIcon);
        m_play->setAccessibleName(QStringLiteral("Play sound"));
    }
}

void SoundsTab::saveAs()
{
    const QString suggested = modified() ? QString() : m_scheme.name;
    const QString name = askName(this, suggested);
    if (name.isEmpty())
        return;
    if (name == QLatin1String(sounds::kDefaultScheme) || name == QLatin1String(sounds::kNoSounds) || name.endsWith(QLatin1String("(modified)"))) {
        QMessageBox::warning(this, QStringLiteral("Save Scheme"), QStringLiteral("You cannot use the name %1 for a scheme. Type a different name.").arg(name));
        return;
    }
    const bool exists = QFileInfo::exists(sounds::savedSchemeFolder(name));
    if (exists
        && QMessageBox::question(this, QStringLiteral("Save Scheme"),
                                 QStringLiteral("A scheme named %1 already exists. Do you want to replace the existing scheme?").arg(name))
               != QMessageBox::Yes)
        return;
    sounds::Scheme scheme = m_scheme;
    scheme.name = name;
    QString error;
    const auto saved = sounds::saveScheme(scheme, exists, &error);
    if (!saved) {
        QMessageBox::warning(this, QStringLiteral("Save Scheme"), error);
        return;
    }
    // (Its sounds now its folder's copies.)
    m_scheme = *saved;
    m_saved = sounds::savedSchemes();
    fillSchemes();
    updateApply();
}

void SoundsTab::deleteScheme()
{
    const QString name = m_scheme.name;
    if (QMessageBox::question(this, QStringLiteral("Delete"), QStringLiteral("Are you sure you want to remove the %1 sound scheme?").arg(name))
        != QMessageBox::Yes)
        return;
    QString error;
    const auto saved = named(name);   // (the list's: it knows its folder)
    if (!saved || !sounds::deleteScheme(*saved, &error)) {
        QMessageBox::warning(this, QStringLiteral("Delete"), error);
        return;
    }
    m_saved = sounds::savedSchemes();
    // (Its sounds were in its folder: what's applied back, else XP's own.)
    m_scheme = m_applied && m_applied->name != saved->name ? *m_applied : sounds::defaultScheme();
    fillSchemes();
    showEvents();
    eventPicked();
    updateApply();
}

void SoundsTab::showScheme(const sounds::Scheme &scheme)
{
    m_scheme = scheme;
    // (One of the list's, if it's that one: its name, and its folder.)
    for (const sounds::Scheme &s : allSchemes())
        if (s.sounds == scheme.sounds) {
            m_scheme = s;
            break;
        }
    for (const QString &sound : std::as_const(m_scheme.sounds))
        if (QFileInfo(sound).isAbsolute() && !m_browsed.contains(sound))
            m_browsed << sound;
    fillSchemes();
    fillSounds();
    showEvents();
    eventPicked();
    updateApply();
}

void SoundsTab::updateApply()
{
    Q_EMIT changed();
}

bool SoundsTab::pending() const
{
    if (m_applied)
        return *m_applied != m_scheme;
    // (turned off, No Sounds is what's there)
    return !(m_off && m_scheme.name == QLatin1String(sounds::kNoSounds) && m_scheme.sounds.isEmpty());
}

bool SoundsTab::apply()
{
    // (a look just applied may have put Windows Default on)
    State state = State::load();
    m_applied = sounds::applied(state);
    if (!pending()) {
        updateApply();
        return true;
    }
    stop();
    QApplication::setOverrideCursor(Qt::WaitCursor);
    LiveSession session;
    QString error;
    const bool ok = sounds::apply(session, state, m_scheme, &error) && state.save(&error);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        QMessageBox::warning(this, window()->windowTitle(), error);
        return false;
    }
    m_applied = m_scheme;
    m_off = false;
    updateApply();
    return true;
}

void SoundsTab::showForScreenshot()
{
    m_scheme = sounds::defaultScheme();
    fillSchemes();
    showEvents();
    if (QTreeWidgetItem *windows = m_events->topLevelItem(0); windows && windows->childCount())
        m_events->setCurrentItem(windows->child(0));
    eventPicked();
}

} // namespace xpl::editor
