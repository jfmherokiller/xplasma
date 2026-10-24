// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// XPlasma's window decoration: KWin's title bars and frames drawn from the
// look's .msstyles by uxtheme's rules, as XP draws a window's non-client
// area (PLAN.md section 5) -- or Windows Classic's, from its scheme.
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

private:
    void reloadLook();
    void updateLayout();
    // The title bar's caption area: past the icon, short of the buttons.
    QRect titleRect() const;
    void paintStyle(QPainter *painter) const;
    void paintClassic(QPainter *painter) const;
    void paintTitle(QPainter *painter) const;

    std::shared_ptr<const Look> m_look;
};

} // namespace xpl::decoration
