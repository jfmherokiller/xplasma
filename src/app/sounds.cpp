// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/sounds.h"

#include "app/inf.h"
#include "app/media.h"
#include "app/paths.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QtEndian>

namespace xpl::sounds {

namespace {

// WINDOWS\Media's sounds: the name XP showed, and the file on the media
// (LAYOUT.INF; I386/<NAME>, or CAB-compressed <NAM>_).
struct MediaSound
{
    const char *name;
    const char *file;
};
constexpr MediaSound kMedia[] = {
    {"chimes.wav", "chimes.wav"},
    {"chord.wav", "chord.wav"},
    {"ding.wav", "ding.wav"},
    {"notify.wav", "notify.wav"},
    {"recycle.wav", "recycle.wav"},
    {"ringin.wav", "ringin.wav"},
    {"ringout.wav", "ringout.wav"},
    {"tada.wav", "tada.wav"},
    {"Windows XP Balloon.wav", "xpballn.wav"},
    {"Windows XP Battery Critical.wav", "xpbatcrt.wav"},
    {"Windows XP Battery Low.wav", "xpbatlow.wav"},
    {"Windows XP Critical Stop.wav", "xpcrtstp.wav"},
    {"Windows XP Default.wav", "xpdef.wav"},
    {"Windows XP Ding.wav", "xpding.wav"},
    {"Windows XP Error.wav", "xperror.wav"},
    {"Windows XP Exclamation.wav", "xpexcl.wav"},
    {"Windows XP Hardware Fail.wav", "xphdfail.wav"},
    {"Windows XP Hardware Insert.wav", "xphdinst.wav"},
    {"Windows XP Hardware Remove.wav", "xphdrem.wav"},
    {"Windows XP Information Bar.wav", "xpinfbar.wav"},
    {"Windows XP Logoff Sound.wav", "xplogoff.wav"},
    {"Windows XP Logon Sound.wav", "xplogon.wav"},
    {"Windows XP Menu Command.wav", "xpmenu.wav"},
    {"Windows XP Minimize.wav", "xpmin.wav"},
    {"Windows XP Notify.wav", "xpnotify.wav"},
    {"Windows XP Pop-up Blocked.wav", "xpblkpop.wav"},
    {"Windows XP Print complete.wav", "xpprint.wav"},
    {"Windows XP Recycle.wav", "xprecycl.wav"},
    {"Windows XP Restore.wav", "xprestor.wav"},
    {"Windows XP Ringin.wav", "xpringin.wav"},
    {"Windows XP Ringout.wav", "xprngout.wav"},
    {"Windows XP Shutdown.wav", "xpshutdn.wav"},
    {"Windows XP Start.wav", "xpstart.wav"},
    {"Windows XP Startup.wav", "xpstartu.wav"},
};

// Sounds Plasma plays that XP never made (it said nothing on plugging the
// power in, or asking for a password): quiet under every scheme.
const char *const kNeverXp[] = {"power-plug", "power-unplug", "dialog-warning-auth"};

// The log-in and lock sounds Plasma has off: turned on for an event that
// has a sound. (file, group, the theme name it plays, the event.)
struct Switch
{
    const char *file;
    const char *group;
    const char *sound;   // written as its Sound=, or null to keep Plasma's
    const char *event;
};
constexpr Switch kSwitches[] = {
    {"plasma_workspace.notifyrc", "Event/startkde", nullptr, "SystemStart"},
    {"plasma_workspace.notifyrc", "Event/exitkde", nullptr, "SystemExit"},
    {"ksmserver.notifyrc", "Event/locked", "service-logout", "WindowsLogoff"},
    {"ksmserver.notifyrc", "Event/unlocked", "service-login", "WindowsLogon"},
};

QString soundsDir()
{
    return paths::localShare() + QLatin1String("/sounds");
}

// XPlasma's own notification events, for the window sounds Plasma has none
// for: the Start button sends them (XpWindowSounds.qml), each plays its
// sound theme name.
QString notifyrcPath()
{
    return paths::localShare() + QLatin1String("/knotifications6/xplasma.notifyrc");
}

QByteArray notifyrc()
{
    const std::pair<const char *, const char *> events[] = {
        {"windowOpen", "window-new"},           {"windowClose", "window-close"},
        {"windowMinimize", "window-minimized"}, {"windowMaximize", "window-maximized"},
        {"windowRestoreUp", "window-unminimized"}, {"windowRestoreDown", "window-unmaximized"},
    };
    QByteArray out = "# Written by XPlasma with a sound scheme: XP's window sounds.\n[Global]\nIconName=preferences-desktop-sound\nComment=XPlasma\n";
    for (const auto &[id, sound] : events)
        out += QByteArray("\n[Event/") + id + "]\nName=" + id + "\nSound=" + sound + "\nAction=Sound\n";
    return out;
}

bool write(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit();
}

// A twentieth of a second of silence, as a WAV (22 kHz, 16-bit, mono).
QByteArray silence()
{
    const quint32 samples = 22050 / 20;
    const quint32 data = samples * 2;
    QByteArray wav(44 + int(data), '\0');
    char *p = wav.data();
    auto u32 = [&](int at, quint32 v) { qToLittleEndian(v, p + at); };
    auto u16 = [&](int at, quint16 v) { qToLittleEndian(v, p + at); };
    memcpy(p, "RIFF", 4);
    u32(4, 36 + data);
    memcpy(p + 8, "WAVEfmt ", 8);
    u32(16, 16);
    u16(20, 1);          // PCM
    u16(22, 1);          // mono
    u32(24, 22050);
    u32(28, 22050 * 2);
    u16(32, 2);
    u16(34, 16);
    memcpy(p + 36, "data", 4);
    u32(40, data);
    return wav;
}

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}

// A name as a folder's: no separators, quotes or hidden names.
QString folderName(const QString &name)
{
    QString out = QString(name).remove(QLatin1Char('"')).trimmed();
    for (QChar &c : out)
        if (c == QLatin1Char('/') || c == QLatin1Char('\\') || c.category() == QChar::Other_Control)
            c = QLatin1Char('-');
    while (out.startsWith(QLatin1Char('.')))
        out.remove(0, 1);
    return out.isEmpty() ? QStringLiteral("Scheme") : out;
}

// XP's registry key for a scheme of the user's (AppEvents\Schemes\Names\<key>).
QString schemeKey(const QString &folder)
{
    QString key = QStringLiteral("XPlasma_");
    for (const QChar c : folder)
        key += c.isLetterOrNumber() ? c : QLatin1Char('_');
    return key;
}

} // namespace

QString appKey(const Event &event)
{
    return event.program == QLatin1String("Windows Explorer") ? QStringLiteral("Explorer") : QStringLiteral(".Default");
}

QList<Scheme> savedSchemes()
{
    QList<Scheme> out;
    const QDir root(paths::userSounds());
    for (const QString &dirName : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase)) {
        const QDir dir(root.filePath(dirName));
        QHash<QString, QString> files;   // (by lower-case name: INFs name them any which way)
        for (const QString &f : dir.entryList(QDir::Files))
            files.insert(f.toLower(), dir.filePath(f));
        for (const QString &infName : dir.entryList({QStringLiteral("*.inf"), QStringLiteral("*.INF")}, QDir::Files)) {
            QFile f(dir.filePath(infName));
            if (!f.open(QIODevice::ReadOnly))
                continue;
            const Inf inf = Inf::parse(f.readAll());
            QMap<QString, Scheme> byKey;   // scheme key -> scheme
            for (const QString &section : inf.sectionNames())
                for (const QString &line : inf.lines(section)) {
                    if (!line.startsWith(QLatin1String("HKCU"), Qt::CaseInsensitive) && !line.startsWith(QLatin1String("HKLM"), Qt::CaseInsensitive))
                        continue;
                    const QStringList fields = inf.fields(line);
                    const QStringList key = fields.value(1).split(QLatin1Char('\\'), Qt::SkipEmptyParts);
                    if (key.size() < 4 || key.at(0).compare(QLatin1String("AppEvents"), Qt::CaseInsensitive) != 0
                        || key.at(1).compare(QLatin1String("Schemes"), Qt::CaseInsensitive) != 0)
                        continue;
                    const QString value = fields.mid(4).join(QLatin1Char(',')).remove(QLatin1Char('"')).trimmed();
                    if (key.at(2).compare(QLatin1String("Names"), Qt::CaseInsensitive) == 0) {
                        byKey[key.at(3).toLower()].name = value;
                    } else if (key.size() == 6 && key.at(2).compare(QLatin1String("Apps"), Qt::CaseInsensitive) == 0) {
                        const QString file = files.value(QString(value).replace(QLatin1Char('/'), QLatin1Char('\\')).section(QLatin1Char('\\'), -1).toLower());
                        if (!file.isEmpty())
                            for (const Event &e : events())
                                if (e.key.compare(key.at(4), Qt::CaseInsensitive) == 0)
                                    byKey[key.at(5).toLower()].sounds.insert(e.key, file);
                    }
                }
            for (Scheme s : byKey) {
                if (s.name.isEmpty())
                    continue;
                s.folder = dirName;
                out.append(s);
            }
        }
    }
    return out;
}

QString savedSchemeFolder(const QString &name)
{
    return paths::userSounds() + QLatin1Char('/') + folderName(name);
}

std::optional<Scheme> saveScheme(const Scheme &scheme, bool replace, QString *error)
{
    const QString dir = savedSchemeFolder(scheme.name);
    const QString display = QString(scheme.name).remove(QLatin1Char('"')).trimmed();
    if (display.isEmpty()) {
        fail(error, QStringLiteral("a scheme needs a name"));
        return std::nullopt;
    }
    if (QFileInfo::exists(dir) && !replace) {
        fail(error, QStringLiteral("%1 already exists").arg(dir));
        return std::nullopt;
    }
    // Built beside it, then put in its place (saved over itself, it reads
    // its own files while they're copied).
    const QString staging = dir + QLatin1String(".xplasma-new");
    QDir(staging).removeRecursively();
    QDir().mkpath(staging);
    const QString folder = QFileInfo(dir).fileName();
    const QString key = schemeKey(folder);
    Scheme saved{display, {}, folder};
    QHash<QString, QString> sources;   // a sound -> its name in the folder
    QStringList copied, reg;
    reg << QStringLiteral("HKCU,\"AppEvents\\Schemes\\Names\\%1\",,,\"%2\"").arg(key, display);
    for (const Event &e : events()) {
        const QString sound = scheme.sounds.value(e.key);
        if (sound.isEmpty())
            continue;
        QString base = sources.value(sound);
        if (base.isEmpty()) {
            const QString file = soundFile(sound, error);
            QFile in(file);
            if (file.isEmpty() || !in.open(QIODevice::ReadOnly)) {
                QDir(staging).removeRecursively();
                fail(error, QStringLiteral("can't read %1").arg(sound));
                return std::nullopt;
            }
            // (XP's by the name it showed them under, the user's by their own)
            const QString name = QFileInfo(sound).fileName();
            base = name;
            for (int n = 2; copied.contains(base, Qt::CaseInsensitive); ++n)
                base = QStringLiteral("%1-%2").arg(n).arg(name);
            if (!write(staging + QLatin1Char('/') + base, in.readAll())) {
                QDir(staging).removeRecursively();
                fail(error, QStringLiteral("can't write %1").arg(staging + QLatin1Char('/') + base));
                return std::nullopt;
            }
            copied << base;
            sources.insert(sound, base);
        }
        saved.sounds.insert(e.key, dir + QLatin1Char('/') + base);
        reg << QStringLiteral("HKCU,\"AppEvents\\Schemes\\Apps\\%1\\%2\\%3\",,,\"%10%\\%MEDIA_DIR%\\%4\"")
                   .arg(appKey(e), e.key, key, base);
    }
    // XP's sound-pack INF: right-click > Install on XP copies the sounds to
    // %WINDIR%\Media\<name> and adds the scheme.
    QString inf;
    inf += QStringLiteral("; %1 -- a sound scheme, saved by XPlasma Properties.\r\n"
                          "; On Windows XP: right-click this file, Install.\r\n\r\n").arg(display);
    inf += QStringLiteral("[Version]\r\nsignature=\"$CHICAGO$\"\r\n\r\n");
    inf += QStringLiteral("[DefaultInstall]\r\nCopyFiles = Scheme.Wav\r\nAddReg = Scheme.Reg\r\n\r\n");
    inf += QStringLiteral("[DestinationDirs]\r\nScheme.Wav = 10,\"%MEDIA_DIR%\"\r\n\r\n");
    inf += QStringLiteral("[Scheme.Reg]\r\n") + reg.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n\r\n");
    inf += QStringLiteral("[Scheme.Wav]\r\n") + copied.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n\r\n");
    inf += QStringLiteral("[Strings]\r\nMEDIA_DIR = \"Media\\%1\"\r\n").arg(folder);
    if (!write(staging + QLatin1String("/install.inf"), inf.toUtf8())) {
        QDir(staging).removeRecursively();
        fail(error, QStringLiteral("can't write %1/install.inf").arg(staging));
        return std::nullopt;
    }
    const QString old = dir + QLatin1String(".xplasma-old");
    QDir(old).removeRecursively();
    if (QFileInfo::exists(dir) && !QDir().rename(dir, old)) {
        QDir(staging).removeRecursively();
        fail(error, QStringLiteral("can't replace %1").arg(dir));
        return std::nullopt;
    }
    if (!QDir().rename(staging, dir)) {
        QDir().rename(old, dir);
        fail(error, QStringLiteral("can't save %1").arg(dir));
        return std::nullopt;
    }
    QDir(old).removeRecursively();
    return saved;
}

bool deleteScheme(const Scheme &scheme, QString *error)
{
    if (scheme.folder.isEmpty())
        return fail(error, QStringLiteral("%1 is one of Windows' schemes").arg(scheme.name));
    const QFileInfo dir(paths::userSounds() + QLatin1Char('/') + scheme.folder);
    if (dir.isSymLink() || !dir.isDir() || dir.absolutePath() != QDir(paths::userSounds()).absolutePath())
        return fail(error, QStringLiteral("%1 isn't a saved scheme").arg(dir.filePath()));
    if (!QDir(dir.filePath()).removeRecursively())
        return fail(error, QStringLiteral("can't delete %1").arg(dir.filePath()));
    return true;
}

QStringList moveSavedSchemes(State &state)
{
    QStringList said;
    const QJsonObject saved = state.settings.value(QStringLiteral("soundSchemes")).toObject();
    if (saved.isEmpty())
        return said;
    QJsonObject left;
    for (auto it = saved.begin(); it != saved.end(); ++it) {
        Scheme s = Scheme::fromJson(it.value().toObject());
        s.name = it.key();
        QString error;
        if (QFileInfo::exists(savedSchemeFolder(s.name)) || saveScheme(s, false, &error)) {
            said << QStringLiteral("Sounds: %1 saved in %2").arg(s.name, savedSchemeFolder(s.name));
        } else {
            left.insert(it.key(), it.value());   // (kept, to try again)
            said << QStringLiteral("Sounds: %1 couldn't be saved as a folder: %2").arg(s.name, error);
        }
    }
    if (left.isEmpty())
        state.settings.remove(QStringLiteral("soundSchemes"));
    else
        state.settings.insert(QStringLiteral("soundSchemes"), left);
    // The one applied, if it was one of these, as its pack has it now: its
    // own files copied into the folder, so the record of what's applied
    // still naming the old ones made it "modified" (Delete greyed out).
    if (const auto now = applied(state); now && saved.contains(now->name) && !left.contains(now->name)
        && Scheme::fromJson(saved.value(now->name).toObject()).sounds == now->sounds)
        for (const Scheme &s : savedSchemes())
            if (s.name == now->name)
                state.settings.insert(QStringLiteral("sounds"), s.toJson());
    return said;
}

const QList<Event> &events()
{
    // Plasma's names for each: KDE's message boxes (information, warning,
    // critical, question), powerdevil's battery alarms (low as
    // battery-caution, critical as battery-low), Plasma's device, trash,
    // log-in and log-out notices, the bell (and the volume's feedback,
    // XP's Default Beep), mail and messages; lock and unlock as XP's
    // Windows Logoff and Logon (XP played them switching users); and the
    // windows opening, closing, minimizing, maximizing and restoring, which
    // Plasma has no events for: XPlasma's Start button plays those
    // (XpWindowSounds.qml, through xplasma.notifyrc).
    static const QList<Event> list = [] {
        const QString windows = QStringLiteral("Windows");
        const QString explorer = QStringLiteral("Windows Explorer");
        auto e = [](const char *key, const char *label, const QString &program, std::initializer_list<const char *> names) {
            Event ev{QLatin1String(key), QLatin1String(label), program, {}};
            for (const char *n : names)
                ev.names << QLatin1String(n);
            return ev;
        };
        return QList<Event>{
            e("SystemAsterisk", "Asterisk", windows, {"dialog-information"}),
            e("Close", "Close program", windows, {"window-close"}),
            e("CriticalBatteryAlarm", "Critical Battery Alarm", windows, {"battery-low"}),
            e("SystemHand", "Critical Stop", windows, {"dialog-error-critical", "dialog-error"}),
            e(".Default", "Default Beep", windows, {"bell-window-system", "bell", "audio-volume-change"}),
            e("DeviceConnect", "Device Connect", windows, {"device-added"}),
            e("DeviceDisconnect", "Device Disconnect", windows, {"device-removed"}),
            e("DeviceFail", "Device Failed to Connect", windows, {"device-added-failed"}),
            e("SystemExclamation", "Exclamation", windows, {"dialog-warning"}),
            e("SystemExit", "Exit Windows", windows, {"desktop-logout"}),
            e("LowBatteryAlarm", "Low Battery Alarm", windows, {"battery-caution"}),
            e("Maximize", "Maximize", windows, {"window-maximized"}),
            e("Minimize", "Minimize", windows, {"window-minimized"}),
            e("MailBeep", "New Mail Notification", windows, {"message-new-email"}),
            e("Open", "Open program", windows, {"window-new"}),
            e("AppGPFault", "Program error", windows, {"dialog-error-serious"}),
            e("SystemQuestion", "Question", windows, {"dialog-question"}),
            e("RestoreDown", "Restore Down", windows, {"window-unmaximized"}),
            e("RestoreUp", "Restore Up", windows, {"window-unminimized"}),
            e("SystemStart", "Start Windows", windows, {"desktop-login"}),
            e("SystemNotification", "System Notification", windows, {"message", "message-new-instant"}),
            e("WindowsLogoff", "Windows Logoff", windows, {"service-logout"}),
            e("WindowsLogon", "Windows Logon", windows, {"service-login"}),
            e("EmptyRecycleBin", "Empty Recycle Bin", explorer, {"trash-empty"}),
        };
    }();
    return list;
}

QJsonObject Scheme::toJson() const
{
    QJsonObject map;
    for (auto it = sounds.cbegin(); it != sounds.cend(); ++it)
        map.insert(it.key(), it.value());
    QJsonObject json{{QStringLiteral("name"), name}, {QStringLiteral("sounds"), map}};
    if (!folder.isEmpty())
        json.insert(QStringLiteral("folder"), folder);
    return json;
}

Scheme Scheme::fromJson(const QJsonObject &json)
{
    Scheme s;
    s.name = json.value(QLatin1String("name")).toString();
    s.folder = json.value(QLatin1String("folder")).toString();
    const QJsonObject map = json.value(QLatin1String("sounds")).toObject();
    for (auto it = map.begin(); it != map.end(); ++it)
        if (!it.value().toString().isEmpty())
            s.sounds.insert(it.key(), it.value().toString());
    return s;
}

Scheme defaultScheme()
{
    // XP's registry defaults (HIVEUSD.INF, AppEvents\Schemes\Apps\*\*\.Default).
    Scheme s{QLatin1String(kDefaultScheme), {}};
    const std::pair<const char *, const char *> sounds[] = {
        {".Default", "Windows XP Ding.wav"},
        {"CriticalBatteryAlarm", "Windows XP Battery Critical.wav"},
        {"DeviceConnect", "Windows XP Hardware Insert.wav"},
        {"DeviceDisconnect", "Windows XP Hardware Remove.wav"},
        {"DeviceFail", "Windows XP Hardware Fail.wav"},
        {"LowBatteryAlarm", "Windows XP Battery Low.wav"},
        {"MailBeep", "Windows XP Notify.wav"},
        {"SystemAsterisk", "Windows XP Error.wav"},
        {"SystemExclamation", "Windows XP Exclamation.wav"},
        {"SystemExit", "Windows XP Shutdown.wav"},
        {"SystemHand", "Windows XP Critical Stop.wav"},
        {"SystemNotification", "Windows XP Balloon.wav"},
        {"SystemStart", "Windows XP Startup.wav"},
        {"WindowsLogoff", "Windows XP Logoff Sound.wav"},
        {"WindowsLogon", "Windows XP Logon Sound.wav"},
        {"EmptyRecycleBin", "Windows XP Recycle.wav"},
    };
    for (const auto &[key, file] : sounds)
        s.sounds.insert(QLatin1String(key), QLatin1String(file));
    return s;
}

QList<Scheme> builtinSchemes()
{
    return {defaultScheme(), Scheme{QLatin1String(kNoSounds), {}}};
}

QStringList mediaSounds()
{
    QStringList out;
    for (const MediaSound &m : kMedia)
        out << QLatin1String(m.name);
    return out;
}

QString soundFile(const QString &sound, QString *error)
{
    if (QFileInfo(sound).isAbsolute()) {
        if (QFileInfo::exists(sound))
            return sound;
        if (error)
            *error = QStringLiteral("Windows cannot find the file %1.").arg(sound);
        return QString();
    }
    for (const MediaSound &m : kMedia) {
        if (sound.compare(QLatin1String(m.name), Qt::CaseInsensitive) != 0)
            continue;
        const QString file = QLatin1String(m.file);
        // (systemFile keeps what it takes off the media: keptFile)
        if (!media::systemFile(file, error))
            return QString();
        return media::keptFile(file);
    }
    if (error)
        *error = QStringLiteral("There is no sound %1 in Windows XP.").arg(sound);
    return QString();
}

bool writeTheme(const Scheme &scheme, const QString &dir, QString *error)
{
    QDir(dir).removeRecursively();
    const QString index = QStringLiteral("[Sound Theme]\nName=%1 (XP)\nComment=Windows XP's sounds, set by XPlasma Properties\n"
                                         "Directories=stereo\n\n[stereo]\nOutputProfile=stereo\n")
                              .arg(scheme.name);
    if (!write(dir + QLatin1String("/index.theme"), index.toUtf8())) {
        if (error)
            *error = QStringLiteral("can't write %1").arg(dir);
        return false;
    }
    const QString stereo = dir + QLatin1String("/stereo/");
    const QByteArray quiet = silence();
    for (const char *name : kNeverXp)
        write(stereo + QLatin1String(name) + QLatin1String(".wav"), quiet);
    for (const Event &e : events()) {
        const QString sound = scheme.sounds.value(e.key);
        QString file;
        if (!sound.isEmpty()) {
            QString why;
            file = soundFile(sound, &why);
            if (file.isEmpty()) {
                if (error)
                    *error = QStringLiteral("%1: %2").arg(e.label, why);
                return false;
            }
        }
        for (const QString &name : e.names) {
            // (the file's own kind, as the theme's readers go by the suffix)
            const QString suffix = file.isEmpty() ? QStringLiteral("wav") : QFileInfo(file).suffix().toLower();
            const QString out = stereo + name + QLatin1Char('.') + (suffix.isEmpty() ? QStringLiteral("wav") : suffix);
            bool ok;
            if (file.isEmpty()) {
                ok = write(out, quiet);
            } else {
                QDir().mkpath(stereo);
                QFile::remove(out);
                ok = QFile::copy(file, out);
            }
            if (!ok) {
                if (error)
                    *error = QStringLiteral("can't write %1").arg(out);
                return false;
            }
        }
    }
    return true;
}

std::optional<Scheme> applied(const State &state)
{
    if (!state.settings.contains(QStringLiteral("sounds")))
        return std::nullopt;
    return Scheme::fromJson(state.settings.value(QStringLiteral("sounds")).toObject());
}

bool apply(Session &session, State &state, const Scheme &scheme, QString *error)
{
    // A theme id per scheme, as the pointers': Plasma's players keep sounds
    // they've played by theme and name.
    const QByteArray key = QJsonDocument(scheme.toJson()).toJson(QJsonDocument::Compact);
    const QString id = QLatin1String(kThemeId) + QLatin1Char('-')
                       + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex().left(8));
    if (!writeTheme(scheme, soundsDir() + QLatin1Char('/') + id, error))
        return false;
    const QStringList group{QStringLiteral("Sounds")};
    if (!state.settings.contains(QStringLiteral("previousSoundTheme"))) {
        const QString current = session.readConfig(QStringLiteral("kdeglobals"), group, QStringLiteral("Theme"));
        if (!current.startsWith(QLatin1String(kThemeId)))
            state.settings.insert(QStringLiteral("previousSoundTheme"), current);
    }
    session.writeConfig(QStringLiteral("kdeglobals"), group, QStringLiteral("Theme"), id);
    for (const Switch &s : kSwitches) {
        const QStringList event{QLatin1String(s.group)};
        if (scheme.sounds.value(QLatin1String(s.event)).isEmpty()) {
            session.deleteConfig(QLatin1String(s.file), event, QStringLiteral("Action"));
            continue;
        }
        session.writeConfig(QLatin1String(s.file), event, QStringLiteral("Action"), QStringLiteral("Sound"));
        if (s.sound)
            session.writeConfig(QLatin1String(s.file), event, QStringLiteral("Sound"), QLatin1String(s.sound));
    }
    // Earlier schemes' themes go.
    for (const QFileInfo &d : QDir(soundsDir()).entryInfoList({QLatin1String(kThemeId) + QLatin1String("-*")}, QDir::Dirs | QDir::NoDotAndDotDot))
        if (d.fileName() != id)
            QDir(d.absoluteFilePath()).removeRecursively();
    write(notifyrcPath(), notifyrc());
    state.settings.insert(QStringLiteral("sounds"), scheme.toJson());
    state.settings.remove(QStringLiteral("soundsOff"));
    return true;
}

void revert(Session &session, State &state)
{
    if (!state.settings.contains(QStringLiteral("sounds")) && !state.settings.contains(QStringLiteral("previousSoundTheme")))
        return;
    const QStringList group{QStringLiteral("Sounds")};
    const QString previous = state.settings.value(QStringLiteral("previousSoundTheme")).toString();
    if (previous.isEmpty() || previous.startsWith(QLatin1String(kThemeId)))
        session.deleteConfig(QStringLiteral("kdeglobals"), group, QStringLiteral("Theme"));
    else
        session.writeConfig(QStringLiteral("kdeglobals"), group, QStringLiteral("Theme"), previous);
    for (const Switch &s : kSwitches) {
        const QStringList event{QLatin1String(s.group)};
        session.deleteConfig(QLatin1String(s.file), event, QStringLiteral("Action"));
        if (s.sound)
            session.deleteConfig(QLatin1String(s.file), event, QStringLiteral("Sound"));
    }
    for (const QFileInfo &d : QDir(soundsDir()).entryInfoList({QLatin1String(kThemeId) + QLatin1String("-*")}, QDir::Dirs | QDir::NoDotAndDotDot))
        QDir(d.absoluteFilePath()).removeRecursively();
    QDir().rmdir(soundsDir());   // (if the user has no themes of their own)
    QFile::remove(notifyrcPath());
    QDir().rmdir(QFileInfo(notifyrcPath()).absolutePath());
    state.settings.remove(QStringLiteral("sounds"));
    state.settings.remove(QStringLiteral("previousSoundTheme"));
}

bool wantedWithLook(const State &state)
{
    return !applied(state) && !state.settings.value(QStringLiteral("soundsOff")).toBool();
}

void turnOff(Session &session, State &state)
{
    revert(session, state);
    state.settings.insert(QStringLiteral("soundsOff"), true);
}

} // namespace xpl::sounds
