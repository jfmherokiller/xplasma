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

void Button::paint(QPainter *painter, const QRectF &repaintArea)
{
    Q_UNUSED(repaintArea)
    if (!isVisible())
        return;
    Decoration *d = xpDecoration();
    const QRect rect = geometry().toRect();
    if (type() == DecorationButtonType::Menu) {
        // The window's icon, 16px, centred on the button row.
        const QRect icon(rect.left(), rect.top() + (rect.height() - 16) / 2, 16, 16);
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
    const char *name = "closebutton";
    if (type() == DecorationButtonType::Minimize)
        name = "minbutton";
    else if (type() == DecorationButtonType::Maximize)
        name = isChecked() ? "restorebutton" : "maxbutton";
    else if (type() == DecorationButtonType::ContextHelp)
        name = "helpbutton";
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
    const PartRef ref{QStringLiteral("window"), schema::partId(u"window", QString::fromLatin1(name)), state, {}};
    // (Its glyph may reach past the button, as Aero Vista's does.)
    QPoint origin;
    const QImage image = look.renderer->overflowing(ref, rect.size(), &origin);
    painter->drawImage(rect.topLeft() - origin, image);
}

} // namespace xpl::decoration
