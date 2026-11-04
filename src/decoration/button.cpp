// SPDX-License-Identifier: GPL-3.0-or-later
#include "decoration/button.h"

#include "core/schema.h"
#include "decoration/decoration.h"

#include <KDecoration3/DecoratedWindow>

#include <QPainter>

namespace xpl::decoration {

using KDecoration3::DecorationButtonType;

Button::Button(DecorationButtonType type, Decoration *decoration)
    : KDecoration3::DecorationButton(type, decoration, decoration)
{
    // A glyph past the button's own rect isn't repainted with it, so a new
    // state repaints the whole title bar.
    const auto repaint = [decoration] { decoration->update(); };
    connect(this, &DecorationButton::hoveredChanged, decoration, repaint);
    connect(this, &DecorationButton::pressedChanged, decoration, repaint);
    connect(this, &DecorationButton::enabledChanged, decoration, repaint);
    connect(this, &DecorationButton::checkedChanged, decoration, repaint);
}

Decoration *Button::xpDecoration() const
{
    return static_cast<Decoration *>(decoration());
}

void Button::place(const QRectF &drawn, const QRectF &clicks)
{
    m_drawn = drawn;
    setGeometry(clicks);
}

void Button::paint(QPainter *painter, const QRectF &repaintArea)
{
    Q_UNUSED(repaintArea)
    if (!isVisible())
        return;
    Decoration *d = xpDecoration();
    const QRect rect = m_drawn.toRect();
    if (type() == DecorationButtonType::Menu) {
        // The window's icon, 16px (or the look's size), centred on the
        // button row.
        const int side = d->look().layout.iconSize;
        const QRect icon(rect.left(), rect.top() + (rect.height() - side) / 2, side, side);
        d->window()->icon().paint(painter, icon);
        return;
    }
    const Look &look = d->look();
    if (look.classic()) {
        classic::CaptionGlyph glyph = classic::CaptionGlyph::Close;
        if (type() == DecorationButtonType::Minimize)
            glyph = classic::CaptionGlyph::Minimize;
        else if (type() == DecorationButtonType::Maximize)
            glyph = isChecked() ? classic::CaptionGlyph::Restore : classic::CaptionGlyph::Maximize;
        else if (type() == DecorationButtonType::ContextHelp)
            glyph = classic::CaptionGlyph::Help;
        // (A Classic caption button looks the same in an inactive window.)
        classic::captionButton(painter, rect, glyph, look.system.palette(), isPressed() && isHovered(), !isEnabled());
        return;
    }
    CaptionButton which = CaptionButton::Close;
    if (type() == DecorationButtonType::Minimize)
        which = CaptionButton::Minimize;
    else if (type() == DecorationButtonType::Maximize)
        which = isChecked() ? CaptionButton::Restore : CaptionButton::Maximize;
    else if (type() == DecorationButtonType::ContextHelp)
        which = CaptionButton::Help;
    // Normal, hot, pushed, disabled (CBS_*); an inactive window's after them.
    int state = 1;
    if (!isEnabled())
        state = 4;
    else if (isPressed() && isHovered())
        state = 3;
    else if (isHovered())
        state = 2;
    if (!d->window()->isActive())
        state += 4;
    const PartRef ref{QStringLiteral("window"), captionButtonPart(which), state, {}};
    if (look.layout.clips(which)) {
        painter->drawImage(rect.topLeft(), look.art(ref, rect.size()));
        return;
    }
    // (Its glyph may reach past the button, as Aero Vista's does.)
    QPoint origin;
    const QImage image = look.buttonArt(ref, rect.size(), &origin);
    painter->drawImage(rect.topLeft() - origin, image);
}

} // namespace xpl::decoration
