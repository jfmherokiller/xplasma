// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// A caption button as XP draws it: the style's CLOSEBUTTON, MAXBUTTON /
// RESTOREBUTTON, MINBUTTON, HELPBUTTON in its four states (an inactive
// window's four after them) -- or Classic's DrawFrameControl buttons -- and
// the window menu, the window's icon.
#include <KDecoration3/DecorationButton>

namespace xpl::decoration {

class Decoration;

class Button : public KDecoration3::DecorationButton
{
    Q_OBJECT

public:
    Button(KDecoration3::DecorationButtonType type, Decoration *decoration);

    void paint(QPainter *painter, const QRectF &repaintArea) override;
    // Where it's drawn, and where it takes clicks: the same, but for a
    // maximized window's, which reach the screen's edges.
    void place(const QRectF &drawn, const QRectF &clicks);

private:
    Decoration *xpDecoration() const;
    QRectF m_drawn;
};

} // namespace xpl::decoration
