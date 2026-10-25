// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/editor/colourpicker.h"

#include "app/state.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QStyleOptionProgressBar>
#include <QStyleOptionSlider>
#include <QVBoxLayout>

#include <cmath>

namespace xpl::editor {

void sendLookPreview(const Adjustments &adjustments)
{
    QDBusMessage signal = QDBusMessage::createSignal(QStringLiteral("/fyi/hotsocket/xplasma/Look"),
                                                     QStringLiteral("fyi.hotsocket.xplasma.Look"), QStringLiteral("Preview"));
    signal << adjustments.toMap();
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
    return QSize(256, QSlider::sizeHint().height() + 6);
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

// --- a custom colour well --------------------------------------------------------------

ColourWell::ColourWell(QWidget *parent)
    : QFrame(parent)
{
    setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    setFixedSize(sizeHint());
}

void ColourWell::setColour(const QColor &colour)
{
    m_colour = colour;
    update();
}

void ColourWell::setChosen(bool chosen)
{
    m_chosen = chosen;
    update();
}

void ColourWell::paintEvent(QPaintEvent *event)
{
    QFrame::paintEvent(event);
    QPainter p(this);
    const QRect inside = contentsRect();
    if (m_colour.isValid())
        p.fillRect(inside, m_colour);
    if (m_chosen) {
        p.setPen(QPen(palette().color(QPalette::WindowText), 1));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
    }
}

void ColourWell::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        Q_EMIT clicked();
}

// --- the dialog ------------------------------------------------------------------------

namespace {

constexpr int kCustomSlots = 16;           // XP's two rows of eight
constexpr const char *kCustomKey = "customColours";
constexpr int kMaxChroma = 150;            // (beyond any sRGB colour's C*)

} // namespace

ColourPicker::ColourPicker(const QColor &initial, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Color"));
    auto *layout = new QVBoxLayout(this);

    // The colour, and its numbers: as XP's dialog shows Color|Solid beside them.
    auto *top = new QHBoxLayout;
    m_swatch = new QLabel;
    m_swatch->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    m_swatch->setFixedSize(64, 48);
    top->addWidget(m_swatch);
    auto *hexRow = new QGridLayout;
    auto *hexLabel = new QLabel(QStringLiteral("He&x:"));
    m_hex = new QLineEdit;
    m_hex->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("#?[0-9a-fA-F]{0,6}")), m_hex));
    m_hex->setMaximumWidth(m_hex->fontMetrics().horizontalAdvance(QStringLiteral("#000000")) + 16);
    hexLabel->setBuddy(m_hex);
    hexRow->addWidget(hexLabel, 0, 0);
    hexRow->addWidget(m_hex, 0, 1);
    top->addLayout(hexRow);
    top->addStretch(1);
    layout->addLayout(top);

    auto *grid = new QGridLayout;
    m_hue = new ColourSlider;
    m_hue->setRange(0, 359);
    m_chroma = new ColourSlider;
    m_chroma->setRange(0, kMaxChroma);
    m_lightness = new ColourSlider;
    m_lightness->setRange(0, 100);
    m_hueValue = new QLabel;
    m_chromaValue = new QLabel;
    m_lightnessValue = new QLabel;
    const struct { const char *label; ColourSlider *slider; QLabel *value; } rows[] = {
        {"&Hue:", m_hue, m_hueValue}, {"&Color:", m_chroma, m_chromaValue}, {"&Lightness:", m_lightness, m_lightnessValue}};
    int row = 0;
    for (const auto &r : rows) {
        auto *label = new QLabel(QLatin1String(r.label));
        label->setBuddy(r.slider);
        r.value->setMinimumWidth(r.value->fontMetrics().horizontalAdvance(QStringLiteral("360°")));
        r.value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(label, row, 0);
        grid->addWidget(r.slider, row, 1);
        grid->addWidget(r.value, row, 2);
        connect(r.slider, &QSlider::valueChanged, this, &ColourPicker::slidersMoved);
        ++row;
    }
    layout->addLayout(grid);

    // Custom colors, as XP keeps them: two rows of eight, Add filling the
    // chosen slot (then the next).
    layout->addWidget(new QLabel(QStringLiteral("Custom colors:")));
    auto *customGrid = new QGridLayout;
    customGrid->setSpacing(4);
    for (int i = 0; i < kCustomSlots; ++i) {
        auto *b = new ColourWell;
        connect(b, &ColourWell::clicked, this, [this, i] {
            m_customSlot = i;
            if (const QColor c(m_custom.value(i)); c.isValid())
                setLch(toLch(c.rgb()));
            showCustom();
        });
        m_customButtons << b;
        customGrid->addWidget(b, i / 8, i % 8);
    }
    layout->addLayout(customGrid);
    auto *add = new QPushButton(QStringLiteral("&Add to Custom Colors"));
    connect(add, &QPushButton::clicked, this, &ColourPicker::addCustom);
    layout->addWidget(add);
    const QJsonArray saved = State::load().settings.value(QLatin1String(kCustomKey)).toArray();
    for (int i = 0; i < kCustomSlots; ++i)
        m_custom << saved.at(i).toString();
    showCustom();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    connect(m_hex, &QLineEdit::textEdited, this, &ColourPicker::hexEdited);
    setLch(toLch((initial.isValid() ? initial : QColor(Qt::black)).rgb()));
}

std::optional<QColor> ColourPicker::pick(const QColor &initial, QWidget *parent, const std::function<void(const QColor &)> &live)
{
    ColourPicker dialog(initial, parent);
    if (live)
        connect(&dialog, &ColourPicker::colourChanged, &dialog, live);
    if (dialog.exec() != QDialog::Accepted) {
        if (live)
            live(initial);
        return std::nullopt;
    }
    return dialog.colour();
}

void ColourPicker::setLch(const Lch &lch)
{
    m_lch = lch;
    for (QSlider *s : {static_cast<QSlider *>(m_hue), static_cast<QSlider *>(m_chroma), static_cast<QSlider *>(m_lightness)})
        s->blockSignals(true);
    m_hue->setValue(int(std::lround(lch.h)) % 360);
    m_chroma->setValue(int(std::lround(std::min(lch.c, double(kMaxChroma)))));
    m_lightness->setValue(int(std::lround(lch.l)));
    for (QSlider *s : {static_cast<QSlider *>(m_hue), static_cast<QSlider *>(m_chroma), static_cast<QSlider *>(m_lightness)})
        s->blockSignals(false);
    showColour();
}

void ColourPicker::slidersMoved()
{
    m_lch = {double(m_lightness->value()), double(m_chroma->value()), double(m_hue->value())};
    showColour();
}

void ColourPicker::hexEdited()
{
    QString text = m_hex->text();
    if (!text.startsWith(QLatin1Char('#')))
        text.prepend(QLatin1Char('#'));
    if (text.size() != 7)
        return;
    const QColor c(text);
    if (!c.isValid())
        return;
    const int cursor = m_hex->cursorPosition();
    setLch(toLch(c.rgb()));
    m_hex->setCursorPosition(cursor);
}

void ColourPicker::showColour()
{
    m_colour = QColor(fromLch(m_lch));
    QPixmap swatch(m_swatch->size() - QSize(4, 4));
    swatch.fill(m_colour);
    m_swatch->setPixmap(swatch);
    m_hueValue->setText(QStringLiteral("%1°").arg(m_hue->value()));
    m_chromaValue->setText(QString::number(m_chroma->value()));
    m_lightnessValue->setText(QString::number(m_lightness->value()));
    // (Not while it's being typed in: the typing is what moved the sliders.)
    if (!m_hex->hasFocus())
        m_hex->setText(m_colour.name());
    // Each strip: the colours along it, the other two held.
    const Lch at = m_lch;
    m_hue->setColours([at](int v) { return QColor(fromLch({at.l, at.c, double(v)})); });
    m_chroma->setColours([at](int v) { return QColor(fromLch({at.l, double(v), at.h})); });
    m_lightness->setColours([at](int v) { return QColor(fromLch({double(v), at.c, at.h})); });
    Q_EMIT colourChanged(m_colour);
}

void ColourPicker::addCustom()
{
    m_custom[m_customSlot] = m_colour.name();
    State state = State::load();
    QJsonArray saved;
    for (const QString &c : std::as_const(m_custom))
        saved.append(c);
    state.settings.insert(QLatin1String(kCustomKey), saved);
    state.save();
    m_customSlot = (m_customSlot + 1) % kCustomSlots;
    showCustom();
}

void ColourPicker::showCustom()
{
    for (int i = 0; i < kCustomSlots; ++i) {
        m_customButtons[i]->setColour(QColor(m_custom.value(i)));
        m_customButtons[i]->setChosen(i == m_customSlot);
    }
}

} // namespace xpl::editor
