// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/window.h"

#include <cmath>

namespace xpl {

DecorationLayout decorationLayout(const NonClientMetrics &m, bool classic, QSize closeArt)
{
    DecorationLayout l;
    l.frame = m.borderWidth + 3;
    l.caption = m.captionHeight + 1;
    if (classic) {
        // SM_CXSIZE - 2 by SM_CYSIZE - 4; min and max touch, close 2px off.
        l.button = QSize(qMax(8, m.captionWidth - 2), qMax(8, m.captionHeight - 4));
    } else {
        // SM_CYSIZE - 4 tall, 2px apart, and as wide as the close button's
        // art is in proportion, rounded half up: Luna's 21x21 art gives
        // 21x21, Aero Vista's 24x12 gives 46x21 (measured on XP; the rule
        // is WackyIdeas' "Calculating the dimensions of a Windows XP
        // Caption Button").
        const int height = qMax(8, m.captionHeight - 4);
        int width = height;
        if (closeArt.width() > 0 && closeArt.height() > 0)
            width = int(std::floor(double(closeArt.width()) / closeArt.height() * m.captionHeight - 4 + 0.5));
        l.button = QSize(qMax(8, width), height);
    }
    return l;
}

} // namespace xpl
