// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// XP's Advanced Appearance dialog, for Windows Classic: an item (Desktop,
// Active Title Bar, Menu, ...), and the size, colours and font XP lets that
// item have, edited on the scheme with the sample following.
#include "app/editor/preview.h"
#include "app/look.h"
#include "core/adjust.h"

#include <QDialog>
#include <QSet>

class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QCheckBox;

namespace xpl::editor {

class ColourButton;

class AdvancedDialog : public QDialog
{
    Q_OBJECT
public:
    AdvancedDialog(const ClassicScheme &scheme, preview::Previewer *previewer, QWidget *parent = nullptr);
    // A visual style (`look` as its file has it): the same items, edited as
    // its adjustments (core/adjust.h) -- every open window following live.
    AdvancedDialog(const Look &look, const Adjustments &adjustments, preview::Previewer *previewer, QWidget *parent = nullptr);
    ClassicScheme scheme() const { return m_scheme; }
    Adjustments adjustments() const { return m_adjust; }
    // The item of that name shown (for screenshots).
    void showItemNamed(const QString &label);

    void done(int result) override;

private:
    void build();
    void showItem();
    void changed();
    void render();
    // (A visual style's.)
    void showStyleItem();
    // The adjustments the controls say, `liveButton` (if any) at `liveColour`.
    Adjustments styleChanged(ColourButton *liveButton = nullptr, const QColor &liveColour = QColor()) const;
    // `turn` on an item's art, and on every item synchronized with it, down
    // the links (an unsynchronized one, and what's below it, left be).
    void cascade(Adjustments &adjust, const QString &item, const Tint &turn) const;

    ClassicScheme m_scheme;
    bool m_styleMode = false;
    Look m_look;                    // (a visual style's, as its file has it)
    Adjustments m_adjust, m_start;  // as edited; as it opened
    Adjustments m_pending;          // what's shown (m_adjust, or the picker's colour on the way)
    class QTimer *m_live = nullptr;
    class QTimer *m_liveStart = nullptr;   // (the taskbar's Start button: redrawn, so less often)
    bool m_previewedStart = false;
    QCheckBox *m_sync = nullptr;    // "Synchronize with ..." (a linked item's)
    QSet<QString> m_unsynced;       // linked items whose box is off
    QCheckBox *m_overlap = nullptr; // "Attempt to correct taskbar overlap" (art with a neighbour's colours)
    preview::Previewer *m_previewer;
    bool m_loading = false;
    QLabel *m_sample;
    QComboBox *m_item, *m_fontFace;
    QSpinBox *m_size, *m_fontSize;
    ColourButton *m_colour1, *m_colour2, *m_fontColour;
    QCheckBox *m_bold, *m_italic;
};

// A colour swatch that opens a colour picker.
class ColourButton : public QWidget
{
    Q_OBJECT
public:
    explicit ColourButton(QWidget *parent = nullptr);
    QColor colour() const { return m_colour; }
    void setColour(const QColor &colour);
    QSize sizeHint() const override;

Q_SIGNALS:
    void picked();
    // While the picker's open: each colour on the way (and the old one again
    // if it's cancelled).
    void changing(const QColor &colour);

private:
    QPushButton *m_button;
    QColor m_colour;
};

} // namespace xpl::editor
