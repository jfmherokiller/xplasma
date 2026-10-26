// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Sounds, as XP's Sounds and Audio Devices > Sounds has them: a sound scheme
// names a sound for each program event (Asterisk, Critical Stop, Device
// Connect, ..., Windows Logon), or none. XP's own scheme, Windows Default,
// is its registry's defaults (HIVEUSD.INF); its sounds are the WAVs setup
// copied into WINDOWS\Media, read from the media as needed
// (media::systemFile) -- nothing kept of Microsoft's in XPlasma.
//
// Plasma plays a sound for an event by a freedesktop sound theme's names
// (dialog-information, device-added, desktop-login...), from the theme
// kdeglobals names. Applying a scheme writes it as such a theme
// (~/.local/share/sounds/xplasma-sounds-*), each event's sound under the
// names Plasma plays for it -- and silence under those of events the scheme
// leaves quiet, so no other theme's sound stands in -- and switches Plasma
// to it; the log-in, log-out, lock and unlock sounds Plasma has off are
// turned on for the events that have one.
#include "app/session.h"
#include "app/state.h"

#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

#include <optional>

namespace xpl::sounds {

struct Event
{
    QString key;          // XP's (AppEvents\EventLabels): "SystemAsterisk"
    QString label;        // "Asterisk"
    QString program;      // the list's group: "Windows", "Windows Explorer"
    QStringList names;    // the sound theme names Plasma plays it as
};
// XP's events Plasma has a sound for, in XP's order (by program, then label).
const QList<Event> &events();

struct Scheme
{
    QString name;
    QMap<QString, QString> sounds;   // event key -> a media sound ("Windows XP Ding.wav") or an absolute path; none absent
    QString folder;                  // the user's own (paths::userSounds()/<folder>); empty for XP's

    QJsonObject toJson() const;
    static Scheme fromJson(const QJsonObject &json);
    bool operator==(const Scheme &other) const { return name == other.name && sounds == other.sounds; }
    bool operator!=(const Scheme &other) const { return !(*this == other); }
};

inline constexpr const char *kDefaultScheme = "Windows Default";
inline constexpr const char *kNoSounds = "No Sounds";
inline constexpr const char *kThemeId = "xplasma-sounds";

// XP's two: Windows Default and No Sounds.
QList<Scheme> builtinSchemes();
Scheme defaultScheme();
// The user's own, each a folder of paths::userSounds() as XP's sound packs
// came: the .wav files and an INF whose AddReg names the scheme and each
// event's sound in XP's registry (HKCU,"AppEvents\Schemes\Names\<key>" and
// "AppEvents\Schemes\Apps\<app>\<event>\<key>"), the files found beside it.
// A pack from the web, dropped in, is one too.
QList<Scheme> savedSchemes();
// `scheme` as one of those, its sounds copied in (XP's taken off the media)
// and an install.inf written that XP itself could install. Replaces one of
// that name only if told to. The scheme as saved, or none with *error.
std::optional<Scheme> saveScheme(const Scheme &scheme, bool replace = false, QString *error = nullptr);
QString savedSchemeFolder(const QString &name);
// One of the user's own gone (its folder); XP's can't be.
bool deleteScheme(const Scheme &scheme, QString *error = nullptr);
// Release 5 kept saved schemes in state (settings' "soundSchemes"): each
// saved as a folder, and gone from there. What it said.
QStringList moveSavedSchemes(State &state);
// XP's key for an event's program in AppEvents\Schemes\Apps (".Default",
// "Explorer").
QString appKey(const Event &event);

// The sounds in XP's WINDOWS\Media ("chimes.wav", "Windows XP Balloon.wav",
// ...), by the names XP showed them under, sorted as its list was.
QStringList mediaSounds();
// A scheme's sound as a file to play: a media sound taken off the media
// (kept in paths::windowsSounds()), or the path it is; empty with *error.
QString soundFile(const QString &sound, QString *error = nullptr);

// The theme, into `dir` (its index.theme and stereo/*.wav).
bool writeTheme(const Scheme &scheme, const QString &dir, QString *error = nullptr);

// What's applied, from state.
std::optional<Scheme> applied(const State &state);
bool apply(Session &session, State &state, const Scheme &scheme, QString *error = nullptr);
// The sound theme the user had, and Plasma's own log-in and lock sounds.
void revert(Session &session, State &state);

// Whether a look applied now brings XP's sounds with it (Windows Default),
// as XP had them on from the start: none applied yet, and the user hasn't
// turned them off.
bool wantedWithLook(const State &state);
// The user's "no XP sounds": revert, and remembered, so looks applied after
// leave the sounds alone -- until a scheme is applied again.
void turnOff(Session &session, State &state);

} // namespace xpl::sounds
