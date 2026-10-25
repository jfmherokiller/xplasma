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

// The custom colours: XP's sunken wells, rows of eight -- as many rows as
// they fill, one at least -- always packed, left to right and down. Click
// one to use it; right-click to remove it; drag it to another place and the
// others make way.
class CustomColours : public QWidget
{
    Q_OBJECT
public:
    explicit CustomColours(QWidget *parent = nullptr);
    QList<QColor> colours() const { return m_colours; }
    void setColours(const QList<QColor> &colours);
    void append(const QColor &colour);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

Q_SIGNALS:
    void picked(const QColor &colour);
    void changed();   // (added, removed or moved: to keep)

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

private:
    int rows() const;
    QRect cell(int index) const;
    int indexAt(QPoint pos) const;   // a cell's index, -1 for none
    void resized();

    QList<QColor> m_colours;
    int m_chosen = -1;     // the one last clicked (framed); none to start
    int m_pressed = -1;    // pressed on, not yet dragged
    int m_dragging = -1;   // its place now, while dragged
    QPoint m_pressPos, m_dragPos;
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
    void saveCustom();

    Lch m_lch;
    QColor m_colour;
    QLabel *m_swatch;
    ColourSlider *m_hue, *m_chroma, *m_lightness;
    QLabel *m_hueValue, *m_chromaValue, *m_lightnessValue;
    QLineEdit *m_hex;
    bool m_fromHex = false;   // (a change typed into m_hex, which it doesn't overwrite)
    CustomColours *m_custom;
};

} // namespace xpl::editor
