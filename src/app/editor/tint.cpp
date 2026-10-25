// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/editor/tint.h"

#include "core/render.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QStyleOptionProgressBar>
#include <QStyleOptionSlider>
#include <QTimer>
#include <QVBoxLayout>

namespace xpl::editor {

void sendTintPreview(const TintSpec &spec)
{
    QDBusMessage signal = QDBusMessage::createSignal(QStringLiteral("/fyi/hotsocket/xplasma/Look"),
                                                     QStringLiteral("fyi.hotsocket.xplasma.Look"), QStringLiteral("TintPreview"));
    signal << spec.toString();
    QDBusConnection::sessionBus().send(signal);
}

// --- the slider ----------------------------------------------------------------------------

ColourSlider::ColourSlider(QWidget *parent)
    : QSlider(Qt::Horizontal, parent)
{
    // (Ticks below: the style's thumb points down, into the strip.)
    setTickPosition(QSlider::TicksBelow);
}

void ColourSlider::setColours(std::function<QColor(int)> colourAt)
{
    m_colourAt = std::move(colourAt);
    update();
}

QSize ColourSlider::sizeHint() const
{
    // (Room under the thumb for the strip's lower half.)
    return QSize(300, QSlider::sizeHint().height() + 6);
}

QSize ColourSlider::minimumSizeHint() const
{
    return QSize(120, sizeHint().height());
}

// The strip's housing: from the thumb's middle to just past its point, along
// the channel the thumb's centre travels, a little wider either side.
QRect ColourSlider::housing() const
{
    QStyleOptionSlider opt;
    initStyleOption(&opt);
    const QRect handle = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this);
    const QRect channel = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, this);
    const int top = handle.top() + handle.height() / 2 - 1;
    return QRect(QPoint(channel.left() - 2, top), QPoint(channel.right() + 2, qMin(height() - 1, handle.bottom() + 5)));
}

int ColourSlider::valueAt(int x) const
{
    QStyleOptionSlider opt;
    initStyleOption(&opt);
    const QRect handle = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this);
    const QRect channel = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, this);
    const int span = qMax(1, channel.width() - handle.width());
    const int pos = qBound(0, x - channel.left() - handle.width() / 2, span);
    return QStyle::sliderValueFromPosition(minimum(), maximum(), pos, span);
}

void ColourSlider::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    // The housing: the style's progress-bar groove, the colours inside it.
    QStyleOptionProgressBar bar;
    bar.initFrom(this);
    bar.rect = housing();
    bar.minimum = 0;
    bar.maximum = 1;
    bar.progress = 0;
    style()->drawControl(QStyle::CE_ProgressBarGroove, &bar, &p, this);
    const QRect inside = bar.rect.adjusted(2, 2, -2, -2);
    if (m_colourAt)
        for (int x = inside.left(); x <= inside.right(); ++x)
            p.fillRect(QRect(x, inside.top(), 1, inside.height()), m_colourAt(valueAt(x)));
    // The thumb, over it.
    QStyleOptionSlider opt;
    initStyleOption(&opt);
    opt.subControls = QStyle::SC_SliderHandle;
    style()->drawComplexControl(QStyle::CC_Slider, &opt, &p, this);
}

void ColourSlider::mousePressEvent(QMouseEvent *event)
{
    // A click on the strip puts the thumb there (and the drag goes on from it).
    QStyleOptionSlider opt;
    initStyleOption(&opt);
    const QRect handle = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this);
    if (event->button() == Qt::LeftButton && !handle.contains(event->pos()))
        setValue(valueAt(event->pos().x()));
    QSlider::mousePressEvent(event);
}

// --- the dialog ------------------------------------------------------------------------

namespace {

Tint fromSliders(int hue, int chroma, int lightness)
{
    Tint t;
    t.hue = hue;
    t.chroma = chroma / 100.0;
    t.lightness = lightness;
    return t;
}

} // namespace

TintDialog::TintDialog(const Look &look, const TintSpec &spec, preview::Previewer *previewer, QWidget *parent)
    : QDialog(parent)
    , m_look(look.tinted(TintSpec()))
    , m_start(spec)
    , m_previewer(previewer)
{
    setWindowTitle(QStringLiteral("Tint"));
    // What the strips show: the style's active title bar colour, tinted.
    m_reference = QColor(0, 84, 227);
    if (m_look.base)
        if (const auto v = m_look.base->property(u"sysmetrics", u"", u"", u"activecaption")) {
            QRgb c;
            if (parseColour(*v, &c))
                m_reference = QColor(c);
        }

    auto *layout = new QVBoxLayout(this);
    m_sample = new QLabel;
    m_sample->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    m_sample->setFixedSize(preview::kAppearanceSize + QSize(4, 4));
    m_sample->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_sample, 0, Qt::AlignHCenter);
    auto *blurb = new QLabel(QStringLiteral("Move the sliders to tint %1. Open windows follow as you go; "
                                            "the taskbar changes when you apply.").arg(m_look.name));
    blurb->setWordWrap(true);
    layout->addWidget(blurb);

    auto *grid = new QGridLayout;
    m_hue = new ColourSlider;
    m_hue->setRange(-180, 180);
    m_chroma = new ColourSlider;
    m_chroma->setRange(0, 200);
    m_lightness = new ColourSlider;
    m_lightness->setRange(-50, 50);
    m_hueValue = new QLabel;
    m_chromaValue = new QLabel;
    m_lightnessValue = new QLabel;
    const struct { const char *label; ColourSlider *slider; QLabel *value; } rows[] = {
        {"&Hue:", m_hue, m_hueValue}, {"&Color:", m_chroma, m_chromaValue}, {"&Lightness:", m_lightness, m_lightnessValue}};
    int row = 0;
    for (const auto &r : rows) {
        auto *label = new QLabel(QLatin1String(r.label));
        label->setBuddy(r.slider);
        r.value->setMinimumWidth(r.value->fontMetrics().horizontalAdvance(QStringLiteral("+180°")));
        r.value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(label, row, 0);
        grid->addWidget(r.slider, row, 1);
        grid->addWidget(r.value, row, 2);
        connect(r.slider, &QSlider::valueChanged, this, &TintDialog::changed);
        ++row;
    }
    layout->addLayout(grid);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton *reset = buttons->addButton(QStringLiteral("&Reset"), QDialogButtonBox::ResetRole);
    connect(reset, &QPushButton::clicked, this, [this] { setTint(Tint()); });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    // (Slider moves gathered up: the windows follow at most every 30 ms.)
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(30);
    connect(m_timer, &QTimer::timeout, this, &TintDialog::flush);

    setTint(spec.base());
    m_timer->stop();
    flush();   // (the sample from the start; not yet shown, so nothing sent)
}

TintSpec TintDialog::tint() const
{
    return m_start.withBase(fromSliders(m_hue->value(), m_chroma->value(), m_lightness->value()));
}

void TintDialog::setTint(const Tint &tint)
{
    for (QSlider *s : {static_cast<QSlider *>(m_hue), static_cast<QSlider *>(m_chroma), static_cast<QSlider *>(m_lightness)})
        s->blockSignals(true);
    m_hue->setValue(int(std::lround(tint.hue)));
    m_chroma->setValue(int(std::lround(tint.chroma * 100)));
    m_lightness->setValue(int(std::lround(tint.lightness)));
    for (QSlider *s : {static_cast<QSlider *>(m_hue), static_cast<QSlider *>(m_chroma), static_cast<QSlider *>(m_lightness)})
        s->blockSignals(false);
    changed();
}

void TintDialog::changed()
{
    const Tint t = fromSliders(m_hue->value(), m_chroma->value(), m_lightness->value());
    m_hueValue->setText(QStringLiteral("%1%2°").arg(t.hue > 0 ? QStringLiteral("+") : QString()).arg(t.hue));
    m_chromaValue->setText(QStringLiteral("%1%").arg(m_chroma->value()));
    m_lightnessValue->setText(QStringLiteral("%1%2").arg(t.lightness > 0 ? QStringLiteral("+") : QString()).arg(t.lightness));
    // Each strip: the reference colour under the tint, that slider's value varying.
    const QColor ref = m_reference;
    auto shown = [ref](const Tint &at) { return QColor(Tinter(at).apply(ref.rgb())); };
    m_hue->setColours([=](int v) { return shown(fromSliders(v, m_chroma->value(), m_lightness->value())); });
    m_chroma->setColours([=](int v) { return shown(fromSliders(m_hue->value(), v, m_lightness->value())); });
    m_lightness->setColours([=](int v) { return shown(fromSliders(m_hue->value(), m_chroma->value(), v)); });
    if (!m_timer->isActive())
        m_timer->start();
}

void TintDialog::flush()
{
    const TintSpec t = tint();
    m_sample->setPixmap(QPixmap::fromImage(m_previewer->appearance(m_look.tinted(t), preview::kAppearanceSize,
                                                                   m_look.system.colour(u"Background"))));
    // (Not from a screenshot run: that one's never on screen.)
    if (isVisible() && !testAttribute(Qt::WA_DontShowOnScreen)) {
        sendTintPreview(t);
        m_sent = true;
    }
}

void TintDialog::done(int result)
{
    m_timer->stop();
    // Cancelled: the windows back to how they were when it opened.
    if (result != Accepted && m_sent)
        sendTintPreview(m_start);
    QDialog::done(result);
}

} // namespace xpl::editor
