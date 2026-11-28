// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// xplasma-edit: XPlasma Properties -- Windows XP's Display Properties, for
// Plasma, its Themes, Desktop and Appearance tabs, Mouse Properties'
// Pointers, Sounds and Audio Devices' Sounds (soundstab.h), and About
// (abouttab.h) -- with OK,
// Cancel and Apply; Apply does what `xplasma apply` does, for what changed
// since the last Apply: only the desktop's wallpaper, say, is set without
// rebuilding the look. Apply is greyed out until something changes; with
// Shift held it's available anyway and rebuilds everything.
//
// The dialog is drawn in whatever widget style the system has (never forced
// to XPlasma); only its samples are drawn by XPlasma, in the look they show.
#include "app/apply.h"
#include "app/editor/preview.h"
#include "app/library.h"
#include "app/pointers.h"
#include "app/startbutton.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QTimer;
class QLabel;
class QListWidget;
class QPushButton;
class QTabWidget;

namespace xpl::editor {

class ColourButton;
class SoundsTab;
class TaskbarTab;

class DisplayProperties : public QDialog
{
    Q_OBJECT
public:
    explicit DisplayProperties(QWidget *parent = nullptr);

    // Every tab (and the Advanced dialog) rendered to DIR as PNGs.
    bool saveScreenshots(const QString &dir);

    // The tab of that name shown ("Sounds").
    void showTab(const QString &name);

    // Apply pressed once the dialog is up, if the look was made by an older
    // XPlasma (Setup, after an update: xplasma-edit --reapply); otherwise
    // nothing.
    void reapply();

    // What the dialog would apply.
    Look look() const;
    Wallpaper wallpaper() const;

    // Closing: windows a look was previewed on go back to the applied one.
    void done(int result) override;

private:
    QWidget *themesTab();
    QWidget *desktopTab();
    QWidget *appearanceTab();
    QWidget *pointersTab();

    void loadLibrary();
    void fillThemes();
    void fillStyles();
    void fillColours();
    void fillSizes();
    void fillWallpapers();

    void themePicked(int index);
    void showBundle(const ThemeBundle &bundle);
    void appearanceChanged();
    void desktopChanged();
    void openAdvanced();
    void openExtras();
    void saveAs();
    // The chosen theme as a .themepack (themepack.h), to share; a pack
    // opened into the user's themes (asked for one when `pack` is empty),
    // and chosen.
    void exportTheme();
public:
    void openThemePack(const QString &pack);
private:
    void deleteTheme();
    bool apply();
    void updateApply();
    bool eventFilter(QObject *watched, QEvent *event) override;

    void renderThemes();
    void renderDesktop();
    void renderAppearance();
    // Pointers: the scheme's roles listed, the chosen one previewed.
    void fillPointerSchemes();
    void showPointers();
    void previewPointer();
    // The scheme as it's set (its customised roles too) saved as the user's
    // own, asking before one is replaced; a saved one deleted.
    void savePointerScheme();
    void deletePointerScheme();
    void pointersChanged();
    bool pointersDiffer() const;
    QList<CursorFrame> pointerFrames(int role);

    Library m_library;
    QList<StyleInfo> m_styles;        // readable ones, in the order shown
    ClassicScheme m_scheme;           // Windows Classic's, as edited
    QString m_themeFile;              // the bundle chosen, unless edited since
    preview::Previewer m_previewer;
    bool m_loading = false;
    // What's on the desktop now, as of the last Apply (or opening).
    QString m_appliedLook;            // lookKey(); empty: unknown
    bool m_outdated = false;          // applied by an older XPlasma (apply.h's lookOutdated)
    Wallpaper m_appliedDesktop;
    QString m_appliedThemeFile;
    // Pointers: the scheme as edited (nullopt: "(None)", Plasma's own),
    // and what's applied.
    QList<pointers::Scheme> m_pointerSchemes;
    std::optional<pointers::Scheme> m_pointers;
    bool m_pointerShadow = true;
    bool m_pointerOutline = true, m_appliedPointerOutline = true;
    std::optional<std::pair<pointers::Scheme, bool>> m_appliedPointers;
    // The Start button's extras (label, logo) as edited, and as applied.
    StartButtonExtras m_startExtras, m_appliedStartExtras;
    // A visual style's adjustments, as Advanced edits them; and whether any
    // running window was shown them live.
    Adjustments m_adjust;
    bool m_previewedLive = false;
    QHash<QString, QList<CursorFrame>> m_cursorCache;   // file ("" + role: the default) -> frames
    int m_previewFrame = 0;

    QTabWidget *m_tabs;
    QPushButton *m_apply;
    // Themes
    QComboBox *m_themes;
    QPushButton *m_delete, *m_export;
    QLabel *m_themeSample;
    // Desktop
    QLabel *m_desktopSample;
    QListWidget *m_wallpapers;
    QComboBox *m_position;
    ColourButton *m_desktopColour;
    // Appearance
    QLabel *m_appearanceSample;
    QComboBox *m_style, *m_colour, *m_size;
    QPushButton *m_advanced, *m_extras;
    // Pointers
    QComboBox *m_pointerScheme;
    QListWidget *m_pointerList;
    QLabel *m_pointerPreview;
    QCheckBox *m_pointerShadowBox, *m_pointerOutlineBox;
    QPushButton *m_pointerDefault, *m_pointerBrowse, *m_pointerSaveAs, *m_pointerDelete;
    QTimer *m_pointerTimer;
    // Sounds
    SoundsTab *m_sounds;
    TaskbarTab *m_taskbar;
};

} // namespace xpl::editor
