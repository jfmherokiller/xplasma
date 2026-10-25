// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// XPlasma's Color dialog: a colour by its lightness, colourfulness and hue
// (CIELAB's LCh, core/tint.h) on sliders whose strips show the colours along
// each, a hex field, and custom colours kept between sessions -- in XP's
// Color dialog's idiom. Every colour Properties asks for comes from it.

#include "core/adjust.h"

#include <QDialog>
#include <QFrame>
#include <QSlider>

#include <functional>
#include <optional>

class QLabel;
class QLineEdit;

namespace xpl::editor {

// Tell every running XPlasma plugin to draw with `adjustments` now (nothing
// saved): fyi.hotsocket.xplasma.Look.Preview.
void sendLookPreview(const Adjustments &adjustments);

// A slider over a strip of colour: the style's own pointed thumb, pointing
// into the strip, which sits in the style's progress-bar housing.
class ColourSlider : public QSlider
{
    Q_OBJECT
public:
    explicit ColourSlider(QWidget *parent = nullptr);
    // The colour shown at a value.
    void setColours(std::function<QColor(int)> colourAt);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    int valueAt(int x) const;
    QRect housing() const;

    std::function<QColor(int)> m_colourAt;
};

// One of XP's custom colour wells: a sunken box of colour (empty: the face),
// a black frame round the chosen one.
class ColourWell : public QFrame
{
    Q_OBJECT
public:
    explicit ColourWell(QWidget *parent = nullptr);
    void setColour(const QColor &colour);
    void setChosen(bool chosen);
    QSize sizeHint() const override { return QSize(22, 18); }

Q_SIGNALS:
    void clicked();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    QColor m_colour;
    bool m_chosen = false;
};

class ColourPicker : public QDialog
{
    Q_OBJECT
public:
    explicit ColourPicker(const QColor &initial, QWidget *parent = nullptr);
    QColor colour() const { return m_colour; }

    // The dialog, modal: the colour chosen, or none if cancelled. `live` hears
    // every colour on the way (for what follows the dialog as it moves).
    static std::optional<QColor> pick(const QColor &initial, QWidget *parent,
                                      const std::function<void(const QColor &)> &live = {});

Q_SIGNALS:
    void colourChanged(const QColor &colour);

private:
    void setLch(const Lch &lch);
    void slidersMoved();
    void hexEdited();
    void showColour();
    void addCustom();
    void showCustom();

    Lch m_lch;
    QColor m_colour;
    QLabel *m_swatch;
    ColourSlider *m_hue, *m_chroma, *m_lightness;
    QLabel *m_hueValue, *m_chromaValue, *m_lightnessValue;
    QLineEdit *m_hex;
    QList<class ColourWell *> m_customButtons;
    QStringList m_custom;   // "#rrggbb", or "" for an empty slot
    int m_customSlot = 0;   // where Add puts the next one
};

} // namespace xpl::editor
