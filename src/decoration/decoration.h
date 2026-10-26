// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// XPlasma's window decoration: KWin's title bars and frames drawn from the
// look's .msstyles by uxtheme's rules, as XP draws a window's non-client
// area (PLAN.md section 5) -- or Windows Classic's, from its scheme.
#include "decoration/button.h"
#include "decoration/look.h"

#include <KDecoration3/Decoration>

#include <QVariant>

namespace xpl::decoration {

class Decoration : public KDecoration3::Decoration
{
    Q_OBJECT

public:
    explicit Decoration(QObject *parent = nullptr, const QVariantList &args = QVariantList());

    bool init() override;
    void paint(QPainter *painter, const QRectF &repaintArea) override;

    const Look &look() const { return *m_look; }

private:
    void reloadLook();
    void updateLayout();
    void updateButtons();
    // The title bar's caption area: past the icon, short of the buttons.
    QRect titleRect() const;
    void paintStyle(QPainter *painter) const;
    void paintClassic(QPainter *painter) const;
    void paintTitle(QPainter *painter) const;

    Button *buttonFor(CaptionButton b) const;

    std::shared_ptr<const Look> m_look;
    QList<Button *> m_paintOrder;   // outermost first on each side
    qreal m_leftEnd = 0;            // the left buttons' right edge
    qreal m_rightStart = 0;         // the right buttons' left edge
    Button *m_menu = nullptr;
    Button *m_help = nullptr;
    Button *m_minimize = nullptr;
    Button *m_maximize = nullptr;
    Button *m_close = nullptr;
};

} // namespace xpl::decoration
