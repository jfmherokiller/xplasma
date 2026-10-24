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
#include <QPoint>

#include <memory>

namespace xpl::decoration {

struct Look
{
    ClassicScheme system;                       // colours, metrics
    std::shared_ptr<const Renderer> renderer;   // null for Windows Classic
    DecorationLayout layout;

    bool classic() const { return !renderer; }
};

// The look xplasmarc names now (Windows Standard if none, or unreadable).
std::shared_ptr<const Look> currentLook();

// The caption text's shadow, where the style draws one.
struct TextShadow
{
    QColor colour;   // invalid: none
    QPoint offset;
};
TextShadow textShadow(const Look &look, bool active);

} // namespace xpl::decoration
