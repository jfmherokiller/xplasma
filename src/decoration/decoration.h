// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// XPlasma's window decoration: KWin's title bars and frames drawn from the
// look's .msstyles, by uxtheme's rules (PLAN.md section 5). For now, the
// spike: a flat caption with the window's title, to see it load into every
// KWin XPlasma supports.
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
    void updateLayout();
};

} // namespace xpl::decoration
