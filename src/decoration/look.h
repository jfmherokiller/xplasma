// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The look the decoration draws: what xplasmarc names (core/config.h) --
// a visual style's renderer and its [SysMetrics], or a Windows Classic
// scheme -- and XP's frame geometry for it. Loaded once and shared by every
// window, again only when xplasmarc names another look.
#include "core/classic.h"
#include "core/render.h"
#include "core/window.h"

#include <QColor>
#include <QHash>
#include <QObject>
#include <QVariantMap>
#include <QPoint>

#include <memory>

namespace xpl::decoration {

struct Look
{
    ClassicScheme system;                       // colours, metrics
    std::shared_ptr<const Renderer> renderer;   // null for Windows Classic
    DecorationLayout layout;

    bool classic() const { return !renderer; }

    // A part drawn at a size, once: every window of that size, and every
    // repaint of one (a title changing, a button hovered), reuses it.
    // (A new look is a new Look: its cache goes with the old.)
    QImage art(const PartRef &ref, QSize size) const;
    // ...a caption button's, its glyph reaching past it (Renderer::overflowing).
    QImage buttonArt(const PartRef &ref, QSize size, QPoint *origin) const;

private:
    struct Cached
    {
        QImage image;
        QPoint origin;
    };
    mutable QHash<QString, Cached> m_art;
    const Cached &cached(const PartRef &ref, QSize size, bool button) const;
};

// The look xplasmarc names now (Windows Standard if none, or unreadable), in
// its tint -- or in the tint XPlasma Properties is previewing.
std::shared_ptr<const Look> currentLook();

// Says when the look changes under the decorations without a reconfigure:
// a preview (fyi.hotsocket.xplasma.Look.Preview on the session bus, adjust.h's
// map of a tint and overrides, sent while Properties edits them). One for the
// whole plugin.
class LookEvents : public QObject
{
    Q_OBJECT
public:
    static LookEvents *instance();
    // Back to xplasmarc's tint (KWin reconfigured: the tint was saved).
    void endPreview();
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void previewLook(const QVariantMap &adjustments);
private:
    LookEvents();
};

// The caption text's shadow, where the style draws one.
struct TextShadow
{
    QColor colour;   // invalid: none
    QPoint offset;
};
TextShadow textShadow(const Look &look, bool active);

} // namespace xpl::decoration
