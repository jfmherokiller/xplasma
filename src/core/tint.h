// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// A tint for a visual style: its colours moved in CIELAB's polar form (LCh),
// which keeps a colour's apparent lightness while its hue turns -- Luna Blue
// rotated to purple reads as Luna, not as a glaring HSV shift.
//
//   * hue: degrees added to every colour's hue;
//   * chroma: how colourful, a factor (0 grey, 1 as drawn, 2 doubled);
//   * lightness: L* added, in proportion to how colourful the colour is, so
//     greys and whites (window faces, text) stay as the style has them.
//
// A result sRGB can't show loses chroma until it can (its hue and lightness
// kept), rather than being clipped channel by channel.

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QSet>
#include <QString>

#include <optional>

namespace xpl {

// A colour in CIELAB's polar form: lightness L* (0-100), chroma C* (0 grey,
// about 130 the most colourful sRGB has), hue h in degrees (0-360).
struct Lch
{
    double l = 0, c = 0, h = 0;
};
Lch toLch(QRgb colour);
// The nearest sRGB colour: out of gamut, it loses chroma (L and h kept).
QRgb fromLch(const Lch &lch);

struct Tint
{
    double hue = 0;         // degrees, -180 to 180
    double chroma = 1;      // 0 to 2
    double lightness = 0;   // L*, -50 to 50
    // A colour laid over, for what has none to turn (Royale Silver's greys):
    // CIELAB's a* and b* added, -128 to 128, in full at mid lightness and
    // fading to none at white and black, so highlights and shadows keep.
    // Lightness then moves greys too, as far as the colour is laid.
    double a = 0, b = 0;
    // Lightness in proportion (before `lightness`): below 1, every L* times
    // it (darker, black kept); above 1, the distance to white divided by it
    // (lighter, white kept). A gradient keeps its shape at another
    // lightness, where adding L* sank its shade to black.
    double lscale = 1;

    // The tint that takes `from` to `to` (as near as the ranges allow): a
    // colourful `from` turned; a near-grey one, which has no hue to turn,
    // with `to`'s colour laid over it.
    static Tint toward(QRgb from, QRgb to);
    bool isIdentity() const;
    // xplasmarc's form: "hue,chroma,lightness" ("50,1,0").
    static std::optional<Tint> parse(const QString &text);
    QString toString() const;
    bool operator==(const Tint &o) const
    {
        return hue == o.hue && chroma == o.chroma && lightness == o.lightness && a == o.a && b == o.b && lscale == o.lscale;
    }
    bool operator!=(const Tint &o) const { return !(*this == o); }
};

// Which tint each part of a style takes: rules, each a selector in the
// style INI's own section syntax and a tint, the most specific matching rule
// winning (a later one among equals). In text -- xplasmarc's Tint=, and the
// live preview signal -- rules are separated by ';':
//
//   *: h=50 c=1 l=0; start::button: keep; window.closebutton: keep
//
// A selector is [sub::]class[.part][(state)], a piece left out matching any;
// "*" is every class. [SysMetrics] colours are parts of "sysmetrics"
// ("sysmetrics.activecaption"). A tint is key=value words -- h (hue), c
// (chroma), l (lightness), a and b (a colour laid over: Tint), ls (lightness
// in proportion) -- or "keep"
// (none); keys this build doesn't know
// are passed over, so a later one can add to the form.
//
// XP's signal colours -- the Start button and All Programs' arrow (green),
// the Close buttons (red), Log Off and Turn Off Computer -- keep theirs unless
// a rule at least as specific names them: a tint on "startpanel" leaves the
// footer's buttons, "startpanel.logoffbuttons: h=40" turns them.
struct TintRule
{
    QString sub, cls, part, state;   // lower-case; empty matches any; cls "*" too
    Tint tint;

    bool operator==(const TintRule &o) const
    {
        return sub == o.sub && cls == o.cls && part == o.part && state == o.state && tint == o.tint;
    }
};

class TintSpec
{
public:
    // Everything in `tint`, but XP's green Start button and red Close
    // buttons, which keep their colours.
    static TintSpec uniform(const Tint &tint);
    // The text form above; or, as first written, "hue,chroma,lightness"
    // (taken as uniform()).
    static std::optional<TintSpec> parse(const QString &text);
    QString toString() const;

    bool isIdentity() const;
    // The tint for a section of the INI (its pieces lower-case), and how
    // specifically it was chosen (higher: more; -1: no rule, no tint).
    std::pair<Tint, int> forSection(QStringView sub, QStringView cls, QStringView part, QStringView state) const;
    // The "*" rule's tint: what a single set of sliders edits.
    Tint base() const;
    // The same spec with the "*" rule's tint replaced (or added).
    TintSpec withBase(const Tint &tint) const;
    // The rule for `selector` (the text form's) replaced, or added; an
    // identity tint removes it. False if the selector doesn't parse.
    bool setRule(const QString &selector, const Tint &tint);

    QList<TintRule> rules;
    bool operator==(const TintSpec &o) const { return rules == o.rules; }
    bool operator!=(const TintSpec &o) const { return !(*this == o); }
};

// A tint's mapping, memoised per colour (a style draws with far fewer colours
// than it has pixels). Thread-safe.
class Tinter
{
public:
    explicit Tinter(const Tint &tint);

    const Tint &tint() const { return m_tint; }
    // The colour tinted; its alpha kept.
    QRgb apply(QRgb colour) const;
    // Every pixel tinted but those whose RGB is one of `keep` (0x00RRGGBB: a
    // part's TransparentColor, the colour key, must stay exactly itself).
    void apply(QImage &image, const QSet<QRgb> &keep = {}) const;

private:
    Tint m_tint;
    mutable QMutex m_lock;
    mutable QHash<QRgb, QRgb> m_memo;   // RGB (alpha 255) -> RGB
};

} // namespace xpl
