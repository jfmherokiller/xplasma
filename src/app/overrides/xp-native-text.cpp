// SPDX-License-Identifier: GPL-3.0-or-later
// XPlasma: plasmashell's text drawn natively -- through fontconfig, so XP's
// smoothing rules (xptext) reach it -- and not by Qt Quick's distance
// fields, which smooth every glyph whatever fontconfig says. Plasma left
// that to qqc2-desktop-style's Kirigami plugin, which sets it for the whole
// program; from 6.8 plasmashell no longer loads it, and its labels came out
// smooth. Set as the panel's plugin loads, before any of its items exist.
#include <QQuickWindow>

namespace {
const bool xplasmaNativeText = [] {
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);
    return true;
}();
}
