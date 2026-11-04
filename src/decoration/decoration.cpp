// SPDX-License-Identifier: GPL-3.0-or-later
#include "decoration/decoration.h"

#include "core/schema.h"

#include <KDecoration3/DecoratedWindow>
#include <KDecoration3/DecorationSettings>
#include <KPluginFactory>

#include <QPainter>

K_PLUGIN_FACTORY_WITH_JSON(XPlasmaDecorationFactory, "fyi.hotsocket.xplasma.decoration.json", registerPlugin<xpl::decoration::Decoration>();)

namespace xpl::decoration {

namespace {

int windowPart(const char *name)
{
    return schema::partId(u"window", QString::fromLatin1(name));
}

} // namespace

Decoration::Decoration(QObject *parent, const QVariantList &args)
    : KDecoration3::Decoration(parent, args)
{
}

bool Decoration::init()
{
    using KDecoration3::DecorationButtonType;
    m_menu = new Button(DecorationButtonType::Menu, this);
    m_help = new Button(DecorationButtonType::ContextHelp, this);
    m_minimize = new Button(DecorationButtonType::Minimize, this);
    m_maximize = new Button(DecorationButtonType::Maximize, this);
    m_close = new Button(DecorationButtonType::Close, this);
    KDecoration3::DecoratedWindow *w = window();
    connect(w, &KDecoration3::DecoratedWindow::activeChanged, this, [this] { update(); });
    connect(w, &KDecoration3::DecoratedWindow::captionChanged, this, [this] { update(); });
    connect(w, &KDecoration3::DecoratedWindow::iconChanged, this, [this] { update(); });
    connect(w, &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateLayout);
    connect(w, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateLayout);
    for (auto signal : {&KDecoration3::DecoratedWindow::minimizeableChanged, &KDecoration3::DecoratedWindow::maximizeableChanged,
                        &KDecoration3::DecoratedWindow::providesContextHelpChanged})
        connect(w, signal, this, &Decoration::updateLayout);
    // (Apply reconfigures KWin: a new look, or new fonts -- or a tint saved,
    // which ends any preview of one. Repainted: a tint or a button order
    // moves no border, so nothing else asks.)
    connect(settings().get(), &KDecoration3::DecorationSettings::reconfigured, this, [this] {
        LookEvents::instance()->endPreview();
        reloadLook();
        update();
    });
    // A tint previewed: every window redrawn in it, live.
    connect(LookEvents::instance(), &LookEvents::changed, this, [this] {
        reloadLook();
        update();
    });
    reloadLook();
    return true;
}

void Decoration::reloadLook()
{
    m_look = currentLook();
    updateLayout();
}

// XP's non-client area: a frame SM_CXSIZEFRAME wide round the window, a
// caption SM_CYCAPTION tall under its top edge. Maximized, the frame is off
// the screen and only the caption shows.
void Decoration::updateLayout()
{
    const DecorationLayout &l = m_look->layout;
    const bool maximized = window()->isMaximized();
    const qreal frame = maximized ? 0 : l.frame;
    setBorders(QMarginsF(frame, frame + l.caption, frame, frame));
    // (Inside the frame, which resizes all the way round -- top edge and
    // corners too: KDecoration takes the title bar first.)
    setTitleBar(QRectF(frame, frame, window()->width(), l.caption));
    updateButtons();
    update();
}

Button *Decoration::buttonFor(CaptionButton b) const
{
    switch (b) {
    case CaptionButton::Menu: return m_menu;
    case CaptionButton::Help: return m_help;
    case CaptionButton::Minimize: return m_minimize;
    case CaptionButton::Maximize:
    case CaptionButton::Restore: return m_maximize;
    case CaptionButton::Close: return m_close;
    }
    return nullptr;
}

// XP's buttons: the window icon 2px in from the left edge; Help (where the
// window has it), minimize, maximize and close 2px in from the right, 2px
// apart (Classic: minimize and maximize touching, 2px before close), all
// 2px below the frame -- unless the look lays them out otherwise
// (core/window.h). A window with neither a minimize nor a maximize box -- a
// dialog -- shows only Close (and Help); with either, both show, the other
// disabled. KWin's buttons XP had none of (keep above, all desktops, shade)
// aren't there.
void Decoration::updateButtons()
{
    const DecorationLayout &l = m_look->layout;
    const int frame = window()->isMaximized() ? 0 : l.frame;
    const bool boxes = window()->isMinimizeable() || window()->isMaximizeable();
    const auto wanted = [&](CaptionButton b) {
        switch (b) {
        case CaptionButton::Help: return window()->providesContextHelp();
        case CaptionButton::Minimize:
        case CaptionButton::Maximize:
        case CaptionButton::Restore: return boxes;
        default: return true;
        }
    };
    const auto sizeOf = [&](CaptionButton b) {
        return QSizeF(l.size(b == CaptionButton::Maximize && window()->isMaximized() && l.sizes.contains(int(CaptionButton::Restore))
                                 ? CaptionButton::Restore
                                 : b));
    };
    // (Classic: only close stands apart.)
    const auto gapAfter = [&](CaptionButton b) { return (m_look->classic() && b != CaptionButton::Close) ? 0 : l.buttonGap; };
    for (Button *b : {m_menu, m_help, m_minimize, m_maximize, m_close})
        b->setVisible(false);
    m_paintOrder.clear();
    // (Where each side's buttons end, for the title; with none, the title
    // starts and ends at the inset.)
    // Each side's buttons, from the screen's edge in.
    QList<std::pair<Button *, QRectF>> left, right;
    qreal x = frame + l.inset.x();
    m_leftEnd = x - l.titleGap;
    for (CaptionButton b : l.left) {
        if (!wanted(b))
            continue;
        left.append({buttonFor(b), QRectF(QPointF(x, frame + l.inset.y()), sizeOf(b))});
        x += sizeOf(b).width();
        m_leftEnd = x;
        x += gapAfter(b);
    }
    x = size().width() - frame - l.inset.x();
    m_rightStart = x + l.titleEnd;
    for (auto it = l.right.crbegin(); it != l.right.crend(); ++it) {
        if (!wanted(*it))
            continue;
        x -= sizeOf(*it).width();
        right.append({buttonFor(*it), QRectF(QPointF(x, frame + l.inset.y()), sizeOf(*it))});
        m_rightStart = x;
        x -= gapAfter(*it);
    }
    // Clicked where they're drawn -- but a maximized window's take the
    // screen's edges too, as far as the top and the corner, and the gaps
    // between them, each the one on its edge side of it: a flung pointer
    // lands on one.
    const auto place = [&](const QList<std::pair<Button *, QRectF>> &side, bool onLeft) {
        for (qsizetype i = 0; i < side.size(); ++i) {
            const auto &[button, drawn] = side[i];
            QRectF clicks = drawn;
            if (window()->isMaximized()) {
                clicks.setTop(0);
                if (onLeft) {
                    if (i == 0)
                        clicks.setLeft(0);
                    if (i + 1 < side.size())
                        clicks.setRight(side[i + 1].second.left());
                } else {
                    if (i == 0)
                        clicks.setRight(size().width());
                    if (i + 1 < side.size())
                        clicks.setLeft(side[i + 1].second.right());
                }
            }
            button->place(drawn, clicks);
            button->setVisible(true);
            m_paintOrder.append(button);
        }
    };
    place(left, true);
    place(right, false);
}

// The title: 4px past the icon (Classic: 2px), ending 2px short of the
// first button -- the geometry the Aurorae theme was cut to.
QRect Decoration::titleRect() const
{
    const DecorationLayout &l = m_look->layout;
    const int top = (window()->isMaximized() ? 0 : l.frame) + l.inset.y();
    const int left = int(m_leftEnd) + l.titleGap;
    return QRect(left, top, qMax(0, int(m_rightStart) - l.titleEnd - left), l.button.height());
}

void Decoration::paint(QPainter *painter, const QRectF &repaintArea)
{
    painter->save();
    // (XP's pixels, doubled at 200% rather than smoothed.)
    painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
    if (m_look->classic())
        paintClassic(painter);
    else
        paintStyle(painter);
    paintTitle(painter);
    // Outermost first -- close, then leftwards: where a glyph reaches past
    // its button (Aero Vista's), the next button paints over it, as on XP.
    for (Button *b : std::as_const(m_paintOrder))
        b->paint(painter, repaintArea);
    painter->restore();
}

// A visual style: CAPTION across the top, FRAMELEFT / FRAMERIGHT down the
// sides below it, FRAMEBOTTOM along the bottom -- each drawn at the window's
// own size, as uxtheme draws a window's frame. Maximized, MAXCAPTION (or
// CAPTION) as wide as the window and its frame, from a frame's width off
// the screen.
void Decoration::paintStyle(QPainter *painter) const
{
    const Renderer &r = *m_look->renderer;
    const DecorationLayout &l = m_look->layout;
    const int state = window()->isActive() ? 1 : 2;   // CS_ / FS_ACTIVE, INACTIVE
    const QString cls = QStringLiteral("window");
    const QSize all = size().toSize();
    const int F = l.frame, H = l.frame + l.caption;
    if (window()->isMaximized()) {
        const PartRef max{cls, windowPart("maxcaption"), state, {}};
        const PartRef ref = r.hasPart(max) ? max : PartRef{cls, windowPart("caption"), state, {}};
        painter->drawImage(QPoint(-F, -F), m_look->art(ref, QSize(all.width() + 2 * F, H)));
        return;
    }
    // (Each drawn once per size and state, and kept: a title changing
    // repaints the bar, not the art.)
    painter->drawImage(QPoint(0, 0), m_look->art({cls, windowPart("caption"), state, {}}, QSize(all.width(), H)));
    const int sideHeight = all.height() - H - F;
    if (sideHeight > 0) {
        painter->drawImage(QPoint(0, H), m_look->art({cls, windowPart("frameleft"), state, {}}, QSize(F, sideHeight)));
        painter->drawImage(QPoint(all.width() - F, H), m_look->art({cls, windowPart("frameright"), state, {}}, QSize(F, sideHeight)));
    }
    painter->drawImage(QPoint(0, all.height() - F), m_look->art({cls, windowPart("framebottom"), state, {}}, QSize(all.width(), F)));
}

// Windows Classic: the raised window edge in the face colour, and the
// caption band -- the start colour to past the icon, the gradient, the end
// colour from short of the buttons. Maximized, the band across the whole
// width, the face below it.
void Decoration::paintClassic(QPainter *painter) const
{
    const ClassicScheme &s = m_look->system;
    const DecorationLayout &l = m_look->layout;
    const QPalette pal = s.palette();
    const bool active = window()->isActive();
    const QColor from = s.colour(active ? u"ActiveTitle" : u"InactiveTitle");
    const QColor to = s.colour(active ? u"GradientActiveTitle" : u"GradientInactiveTitle");
    const QRect all(QPoint(0, 0), size().toSize());
    const int bar = s.metrics.captionHeight;
    if (window()->isMaximized()) {
        painter->fillRect(all, pal.color(QPalette::Button));
        classic::gradientFill(painter, QRect(0, 0, all.width(), bar), from, to);
        return;
    }
    const int F = l.frame;
    const int Lc = F + 2 + 16 + 2;
    const int Rc = F + 2 + 3 * l.button.width() + l.buttonGap + 2;
    painter->fillRect(all, pal.color(QPalette::Button));
    classic::raisedEdge(painter, all, pal);
    painter->fillRect(QRect(F, F, Lc - F, bar), from);
    classic::gradientFill(painter, QRect(Lc, F, all.width() - Lc - Rc, bar), from, to);
    painter->fillRect(QRect(all.width() - Rc, F, Rc - F, bar), to);
}

// The title: the WM font (the look's caption font, as apply sets it), the
// title colours, left and vertically centred, cut short with "..."; the
// style's text shadow under it.
void Decoration::paintTitle(QPainter *painter) const
{
    const bool active = window()->isActive();
    const QRect rect = titleRect();
    const QFont font = settings()->font();
    painter->setFont(font);
    const QString text = painter->fontMetrics().elidedText(window()->caption(), Qt::ElideRight, rect.width());
    const int flags = int(m_look->layout.titleAlign) | Qt::AlignVCenter | Qt::TextSingleLine;
    if (const TextShadow shadow = textShadow(*m_look, active); shadow.colour.isValid()) {
        painter->setPen(shadow.colour);
        painter->drawText(rect.translated(shadow.offset), flags, text);
    }
    painter->setPen(m_look->system.colour(active ? u"TitleText" : u"InactiveTitleText"));
    painter->drawText(rect, flags, text);
}

} // namespace xpl::decoration

#include "decoration.moc"
