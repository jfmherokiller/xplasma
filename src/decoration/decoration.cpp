// SPDX-License-Identifier: GPL-3.0-or-later
#include "decoration/decoration.h"

#include <KDecoration3/DecoratedWindow>
#include <KDecoration3/DecorationSettings>
#include <KPluginFactory>

#include <QPainter>

K_PLUGIN_FACTORY_WITH_JSON(XPlasmaDecorationFactory, "fyi.hotsocket.xplasma.decoration.json", registerPlugin<xpl::decoration::Decoration>();)

namespace xpl::decoration {

namespace {
// Luna's sizes at Tahoma 8 (SM_CYCAPTION 25 + 1, SM_CXSIZEFRAME 4), until
// they come from the look.
constexpr qreal kCaption = 26;
constexpr qreal kFrame = 4;
} // namespace

Decoration::Decoration(QObject *parent, const QVariantList &args)
    : KDecoration3::Decoration(parent, args)
{
}

bool Decoration::init()
{
    KDecoration3::DecoratedWindow *w = window();
    connect(w, &KDecoration3::DecoratedWindow::activeChanged, this, [this] { update(); });
    connect(w, &KDecoration3::DecoratedWindow::captionChanged, this, [this] { update(); });
    connect(w, &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateLayout);
    connect(w, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateLayout);
    updateLayout();
    return true;
}

void Decoration::updateLayout()
{
    const bool maximized = window()->isMaximized();
    const qreal frame = maximized ? 0 : kFrame;
    setBorders(QMarginsF(frame, kCaption, frame, frame));
    setTitleBar(QRectF(frame, 0, window()->width(), kCaption));
    update();
}

void Decoration::paint(QPainter *painter, const QRectF &repaintArea)
{
    Q_UNUSED(repaintArea)
    const bool active = window()->isActive();
    const QRectF all = rect();
    painter->fillRect(all, active ? QColor(0x00, 0x54, 0xe3) : QColor(0x7a, 0x96, 0xdf));
    const QRectF caption(borderLeft() + 6, 0, all.width() - borderLeft() - borderRight() - 12, borderTop());
    QFont font = settings()->font();
    painter->setFont(font);
    painter->setPen(active ? Qt::white : QColor(0xd8, 0xe4, 0xf8));
    painter->drawText(caption, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, window()->caption());
}

} // namespace xpl::decoration

#include "decoration.moc"
