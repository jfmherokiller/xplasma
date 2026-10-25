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

struct Tint
{
    double hue = 0;         // degrees, -180 to 180
    double chroma = 1;      // 0 to 2
    double lightness = 0;   // L*, -50 to 50

    bool isIdentity() const;
    // xplasmarc's form: "hue,chroma,lightness" ("50,1,0").
    static std::optional<Tint> parse(const QString &text);
    QString toString() const;
    bool operator==(const Tint &o) const { return hue == o.hue && chroma == o.chroma && lightness == o.lightness; }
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
// (chroma), l (lightness) -- or "keep" (none); keys this build doesn't know
// are passed over, so a later one can add to the form.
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
