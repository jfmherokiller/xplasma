// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/window.h"

namespace xpl {

DecorationLayout decorationLayout(const NonClientMetrics &m, bool classic)
{
    DecorationLayout l;
    l.frame = m.borderWidth + 3;
    l.caption = m.captionHeight + 1;
    if (classic) {
        // SM_CXSIZE - 2 by SM_CYSIZE - 4; min and max touch, close 2px off.
        l.button = QSize(qMax(8, m.captionWidth - 2), qMax(8, m.captionHeight - 4));
    } else {
        // Square, SM_CYSIZE - 4, 2px apart (measured, Luna).
        l.button = QSize(qMax(8, m.captionHeight - 4), qMax(8, m.captionHeight - 4));
    }
    return l;
}

} // namespace xpl
