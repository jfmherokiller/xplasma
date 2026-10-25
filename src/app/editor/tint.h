// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Tint: a visual style's colours moved in LCh (core/tint.h) -- hue,
// colourfulness, lightness -- on sliders whose strips show what the style's
// title-bar colour becomes at each value, and every window following live
// while they move (fyi.hotsocket.xplasma.Look.TintPreview on the session
// bus: the style in every app, the window borders in KWin).

#include "app/editor/preview.h"
#include "app/look.h"
#include "core/tint.h"

#include <QDialog>
#include <QSlider>

#include <functional>

class QLabel;
class QTimer;

namespace xpl::editor {

// Tell every running XPlasma plugin to draw in `spec` now (nothing saved).
void sendTintPreview(const TintSpec &spec);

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

class TintDialog : public QDialog
{
    Q_OBJECT
public:
    // `look` untinted; `spec` the one to start from (and to go back to on
    // Cancel). The sliders edit its "*" rule; its other rules are kept.
    TintDialog(const Look &look, const TintSpec &spec, preview::Previewer *previewer, QWidget *parent = nullptr);
    TintSpec tint() const;

    void done(int result) override;

private:
    void changed();
    void flush();
    void setTint(const Tint &tint);

    Look m_look;
    TintSpec m_start;
    preview::Previewer *m_previewer;
    QColor m_reference;   // the style's title-bar colour, which the strips show tinted
    QLabel *m_sample;
    ColourSlider *m_hue, *m_chroma, *m_lightness;
    QLabel *m_hueValue, *m_chromaValue, *m_lightnessValue;
    QTimer *m_timer;
    bool m_sent = false;
};

} // namespace xpl::editor
