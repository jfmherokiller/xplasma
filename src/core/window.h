// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// XP's window frame: the sizes its border and title bar are laid out by,
// from the look's NONCLIENTMETRICS. The window decoration draws by them, and
// the Aurorae theme the app makes is cut by them.
#include "core/classic.h"

#include <QSize>

namespace xpl {

struct DecorationLayout
{
    int frame = 4;            // SM_CXSIZEFRAME
    int caption = 26;         // SM_CYCAPTION
    QSize button;             // caption buttons
    int buttonGap = 2;
};
// (Windows Classic's buttons are shaped differently from a visual style's.)
// A visual style's buttons take their shape from `closeArt`, one frame of
// its CLOSEBUTTON background.
DecorationLayout decorationLayout(const NonClientMetrics &metrics, bool classic, QSize closeArt = QSize());

} // namespace xpl
