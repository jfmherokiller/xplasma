# XPlasma — plan

XPlasma themes KDE Plasma from a Windows XP `.msstyles`. It covers the window
decorations, taskbar and Start menu, tray, fonts, colours, icons, sounds,
GTK and Flatpak apps, and every Qt app's widgets. This file says how it's
built and why, where it stands, and what's next. Bugs and measured
differences from XP are in NOTES.md, and smaller wants are in WISHLIST.md.

## 1. The rule

**Read XP's own files, and draw by XP's own rules.** Never translate XP into
a generic engine's format and then patch the engine back toward XP.

We've learned this twice:

- **Kvantum** (xp2plasma's widget style). kvantum-xp carried 26 patches to
  upstream Kvantum. Sixteen of them dragged its rendering back toward
  uxtheme, and each one broke when upstream released. The translation into
  Kvantum's format lost information: no `[Globals]`, no `Class(State)`, no
  DPI image sets, and rotated scroll art where XP ships vertical art. It was
  replaced by XPlasma's own Qt style, which reads the `.msstyles` itself.
- **Aurorae** (the window decoration until release 5). XPlasma generated
  an Aurorae theme, and overrode Aurorae's QML to add XP's title-text shadow
  and dialog buttons. From Plasma 6.7, KWin moves every SVG Aurorae theme to
  Aurorae's new C++ engine each time it starts, and that engine has no QML,
  so the shadow and the dialog buttons were lost after every login. It was
  replaced by XPlasma's own decoration (§5).

## 2. How it fits together

| Part | What it does |
| --- | --- |
| `src/core` | Reads `.msstyles` (PE resources, DIB, the INI cascade) and `.theme` files, and renders parts the way uxtheme does. Everything else is built on it. |
| `src/style` | The Qt 5 and Qt 6 style plugin (`libxplasma`). It draws every widget from the core, live. |
| `src/app` | Setup, the `xplasma` CLI, the XPlasma Properties editor, and the generators that apply and reset run: colours, fonts, the decoration, the Plasma theme, Start menu art, icons, pointers, sounds, the GTK 3/4 theme, and the Flatpak extension. |
| `xplasma-service` | What XPlasma looks after through the session: XP's text kept to the display's scale. |
| Start menu | XPlasma's own plasmoid (`fyi.hotsocket.xplasma.start`). Only its data changes with the look. |
| Widget forks | The tray, notifications and task manager, patched and built from Plasma's source once per Plasma series. From 6.5 on, Plasma builds these into plugins, so a home-folder copy can't stand in for them. |
| `src/tools` | `xplasma-render`, `xplasma-gallery` and the other dev tools. |
| `refharness`, `tests/reference` | The XP VM as a pixel reference: real uxtheme and comctl32 draw, and we compare. |

README's Layout table has the paths. It also has the build: Clang
cross-builds for Linux from FreeBSD or Linux, one SDK per Plasma series, and
`ci/release.sh` on Jenkins publishing to xplasma.hotsocket.fyi.

**Range:** Plasma 6.3 (Debian stable's) and newer, built against Qt 6.8.
Wayland first; X11 is second-class.

## 3. Decisions that hold

- **Public Qt API only.** That gives one style binary per Qt major, loading
  into every newer Qt. `check-abi.sh` gates it: no private API, no C++
  runtime symbols bound to Qt, only Qt's plugin entry points exported, and a
  glibc floor. The Qt 6.6.3 build ran on 6.9.1 and in PySide6 6.11.2.
- **A `QProxyStyle` over Qt's "Windows" style.** This mirrors XP: what the
  theme covers, we draw, and the rest falls through, as comctl32 falls back
  to classic drawing.
- **The style reads the `.msstyles` at runtime.** Nothing is generated in
  between. Apply freezes a copy of the look, `xplasmarc` names it, and both
  are written by rename. A file is never changed under a running app,
  because an in-place write crashes everything that has it mapped (the
  kvantum-xp SIGBUS).
- **uxtheme's cascade, exactly.** Lookups go (part, state), then (part, 0),
  then (0, 0). Each step tries `Sub::Class` → `Class` → `[Globals]`, and
  `[Class(State)]` is the (0, state) step.
- **Safety.** plasmashell and KWin load our code, so a crash takes down the
  session:
  - every read is bounds-checked;
  - the parsers are fuzzed (`./fuzz.sh`);
  - symbols are hidden;
  - `XPLASMA_SAFE=1` falls back to the plain Windows style;
  - a theme that won't load logs once and draws Classic.
- **Graceful degradation, as a ladder.** Missing art never draws wrong:

  | Step | What draws |
  | --- | --- |
  | L0 | Exact art for `Sub::Class.Part(State)` |
  | L1 | The same part without the subclass |
  | L2 | A sibling part the theme has (`TopTabItem` for a missing edge variant) |
  | L3 | Synthesised from the part's own colours (BorderFill, Fill, TextColor) |
  | L4 | Classic drawing in the theme's system colours |

- **Context, as XP's `SetWindowTheme` would set it.** A tool button in a
  toolbar draws as `Toolbar`, a file dialog's places panel as
  `PlacesBar::Toolbar`, and a tab page in a dialog gets `Tab.Body`. An
  `xplasma-class` property on a widget or ancestor sets the subclass
  explicitly. The rules also work without a QWidget, for QtQuick controls.
- **Live.** KDE re-creates the style on every StyleChanged, so a new
  `xplasmarc` reaches running KDE apps. The plugin watches `xplasmarc` too,
  for Qt apps without KDE's platform theme.
- **Adjustments are a wrapping, not a copy.** `Theme::adjusted` lays a
  tint (colours moved in LCh, each bitmap frame by its part and state's
  rule) and property overrides (any INI property replaced) over a loaded
  style; the frozen `.msstyles` never changes, `xplasmarc`'s `Tint=` and
  `Overrides=` name them. XP's Advanced Appearance edits them for visual
  styles; while it does, `fyi.hotsocket.xplasma.Look.Preview` (a map:
  `tint`, `overrides`) on the session bus has the style (every app) and the
  decoration (KWin) re-wrap at once. What only Apply changes: the taskbar
  art, GTK, and KDE's colour scheme (the apps' palette).
- **What's hard to replace takes its settings as data, per part.** The
  decoration only updates at a login, so nothing a later UI might want is
  hard-coded in it. A tint is a spec of rules by INI section
  (`*: h=50; window.caption: h=-30 c=1.4; start::button: keep`, core/tint.h),
  the most specific winning, unknown words passed over; even XP's green
  Start and red Close are default rules the app writes, not plugin code.
- **Classic is ours.** Windows Classic schemes are drawn by our own code,
  with all of a scheme's colours and NONCLIENTMETRICS sizes, rather than
  borrowed from Qt's Windows style.
- **Text as XP drew it.** XP's "Standard" smoothing applies: one-bit glyphs
  at the sizes a font's gasp table says, XP's own fonts fully hinted and
  unkerned, every other font slightly hinted. It's set through fontconfig,
  scaled to the display (§6), and `xplasma-service` keeps it matched when
  the scale changes and keeps it last in fonts.conf when KDE rewrites that.
- **The VM decides.** Bitmaps must match real uxtheme pixel for pixel,
  composited over black and over white. Text is held to a measured margin,
  since FreeType will never equal GDI glyph for glyph. Undocumented
  behaviour is measured on XP, not guessed.

## 4. Where it stands

| Area | State | Result |
| --- | --- | --- |
| Core | Done | 128/128 styles read identically to the old parser, and it matched XP's GDI wherever they disagreed. Fuzzed for an hour (8.6 M theme, 1.8 M DIB, 5.1 M INI inputs), clean. |
| Renderer | Done | 5195/5271 parts pixel-exact across Microsoft's five styles (98.6%). Metrics are exact for every part. |
| Style | Done | 107/113 control cases pixel-exact per style (Luna Silver, Royale, Royale Noir, Zune, Embedded); Luna Blue/Olive 92/113. |
| Classic | Done | 105/113 against real XP with visual styles off. |
| Context | Done | Toolbars, places bar, dialog tab body, MDI, and QtQuick controls in System Settings. |
| Live reload | Done | `tests/reference/live_reload.py`: a running app matches a fresh one after each switch. |
| The app | Done | C++/Qt 6 on the core: Setup, CLI, editor, generators. |
| GTK, Flatpak | Done | A GTK 3/4 theme from the look, and an `org.kde.KStyle.XPlasma` extension for Flatpak Qt 6 apps. |
| 2× displays | Done | Art doubled unsmoothed, icons from XP's art at double size or doubled, text smoothing by device pixels, kept to the scale mid-session. |
| Window decoration | Done | XPlasma's own KDecoration3 plugin, one build for Plasma 6.3 and newer (§5). |
| Releases | Live | Release 4, at xplasma.hotsocket.fyi, with update checks and a version history. |

The known misses, and why:

- **Three control cases, in every style:** Qt-side and not drawable from a
  style. QTabBar scrolls an overflowing row by pixels where XP scrolls by
  whole tabs (two cases), and QStatusBar hard-codes its message position.
- **Luna Blue/Olive's extra eleven:** ±1 colour rounding on antialiased
  edges (Qt's blend approximates /255).

## 5. Done: XPlasma's own window decoration

`src/decoration`, a KDecoration3 plugin (`fyi.hotsocket.xplasma.decoration`)
that reads the frozen look through `src/core` and draws XP's Window class by
uxtheme's rules, the way `libxplasma` draws widgets. It replaced the Aurorae
theme and its QML overrides (2026-10-23), so every Plasma XPlasma supports
draws windows the same way.

### What it draws, and from where

| Piece | Source |
| --- | --- |
| Caption and frame (active, inactive, maximized) | Window class `CAPTION`, `MAXCAPTION`, `FRAMELEFT`/`RIGHT`/`BOTTOM`, sized by the look's metrics (`decorationLayout()` in `src/core/window`) |
| Caption text | The caption font, with `TEXTSHADOWCOLOR`, `TEXTSHADOWOFFSET` and `TEXTSHADOWTYPE` |
| Buttons | `CLOSEBUTTON`, `MINBUTTON`, `MAXBUTTON`, `RESTOREBUTTON`, `HELPBUTTON` in every state, and the window's icon as its menu. XP's rule: a window with neither minimize nor maximize shows only Close (and Help); with either, both show, the other disabled. KWin's buttons XP had none of (keep above, all desktops, shade) aren't there. |
| Classic | Gradient captions and 3D edges from the scheme's colours and metrics; the buttons' glyphs (Help's "?" too) in Marlett, from the user's XP fonts |
| 2× | Bitmaps doubled unsmoothed; text and Marlett drawn at the device size |

Not drawn: tool windows' small captions. KDecoration3 doesn't tell a
decoration a window's type (WISHLIST.md, Not wanted).

Checked against XP itself (the VirtualBox VM, Windows Classic, 2026-10-24):
the Help and Close buttons, the small close button's size rule, the menu
check, bullet and arrow, and the slider thumb, pixel for pixel.

### How it ships

- **One build for every series:** against Plasma 6.3's KDecoration3, linking
  only its public library. The same binary loads into KWin 6.3, 6.7 and 6.8.
- **Switching looks** rewrites the frozen look and `xplasmarc`; KWin is told
  to reconfigure, and windows change on the spot.
- **A new or updated plugin** needs a new login, because KWin finds plugins
  only at startup. Apply says so ("Please log out and back in to apply the
  new window decorations."), and `check-forks` sets the decoration before
  KWin starts at the next login.
- **Reset** sets Breeze back. An older install's Aurorae theme and QML
  override are removed by the first apply once KWin has the new decoration.

### Risks

- KWin's decoration API is Plasma-internal and may change in any release.
  The plugin is small and in one place; a newer series that breaks it gets
  a version check in code, or a build of its own.
- A user's own Aurorae themes stay theirs: only XPlasma's was replaced.

## 6. Reference: hard-won facts

Each is measured, and each lives in code with a test. Here's what they are,
so nobody re-learns them:

- **Push buttons.** SIZINGMARGINS are visual slices only; layout padding is
  CONTENTMARGINS (Luna: 8,8,9,9 vs 3,3,3,3). DEFAULTED (frame 5) is a whole
  bitmap for the normal state only. Luna's 73×21 visible button has a
  transparent rim, so the widget is 75×23.
- **Tabs.** About 5px of padding a side. The selected tab is TopTabItem. The
  last art row is pane colour where the tab merges, so it needs the corner
  junctions.
- **Combo box.** A focused non-editable combo fills its field with
  Highlight. `State_Selected` is not pressed.
- **Progress.** The percentage sits beside the bar. Chunks are
  ProgressChunkSize plus ProgressSpaceSize, inside the groove.
- **Scroll bars.** Sixteen arrow frames with a glyph on top; the gripper is
  centred on the thumb. Vertical art is separate: never rotate.
- **Trackbar.** The thumb is the pentagon pointing at the ticks; the
  rectangle is only for ticks on both sides.
- **Menus and tooltips** are unthemed on XP: system colours, FlatMenus,
  MenuHilight.
- **Frames.** A plain sunken frame has no msstyles part; it's a Classic 3px
  edge. The focus rectangle is a 1px 50% dotted checker.
- **Variants.** The default is `FILERESNAMES[0]`, not the alphabetically
  first. A `.theme`'s ColorStyle/Size maps through COLORNAMES/SIZENAMES.
- **Colours.** KDE `[Colors:Window]` is XP ButtonFace; XP Window is KDE
  `[Colors:View]`.
- **Fonts** reach running apps only on
  `org.kde.KDEPlatformTheme.refreshFonts`.
- **Plugins in use** are never overwritten in place (SIGBUS); write, then
  rename.
- **Comparing renders.** Composite over black and over white: un-premultiplying
  is only exact to ±1.
- **Unsigned styles.** XP refuses unsigned fan styles, so uxtheme answers
  come from Microsoft's five.
- **Qt's BMP reader** leaves pixels an RLE stream never sets uninitialised,
  so the core decodes RLE itself.
- **Fontconfig at 2×.** Qt asks fontconfig about a font at its unscaled size
  and draws it at the scaled one, so the smoothing rules divide sizes by the
  display scale.
- **Fontconfig in running apps.** Qt reads fontconfig's configuration once
  (`FcInit`) and never again, so new rules reach only programs started
  after them; the shell is restarted for them.
- **Marlett.** DrawFrameControl's glyphs (caption buttons, check marks,
  radio buttons, menu bullets and arrows) are Marlett characters, one-bit
  and fully hinted: a caption button's at its smaller side less 4, centred;
  the rest at the 13 px check size. Qt's FreeType draws them exactly as
  GDI did; the font comes from the user's XP CD, never from our source.
- **Scaled art.** QtSvg's `image-rendering` honours `optimizeSpeed` (no
  smoothing), not `pixelated`.
- **Icons.** KIconThemes tries a theme's file types in turn, each at every
  size, so any PNG beats an exact-size SVG, and it resizes PNGs smoothly.
  XPlasma's theme gives KDE SVGs only (`KDE-Extensions=.svg`).
- **Aurorae.** From 6.7, KWin moves `org.kde.kwin.aurorae` SVG themes to
  `org.kde.kwin.aurorae.v2` at every start (`migrateAuroraeTheme`).
- **Window rules.** A Wayland window can't keep itself on top or drop its
  minimize box; KWin rules (`kwinrulesrc`, written on apply) do it.

## 7. Reference: Qt element → msstyles part

State numbers follow uxtheme. A strip's frame is state − 1, or frame 0 when
the strip is shorter.

| Qt | msstyles class.part |
| --- | --- |
| QPushButton | `Button.PushButton` (normal, hot, pressed, disabled, defaulted) |
| QCheckBox / QRadioButton | `Button.CheckBox` (12 states) / `Button.RadioButton` (8) |
| QGroupBox | `Button.GroupBox` and its TextColor |
| Tool buttons | `Toolbar.Button`, `SplitButton`, `SplitButtonDropDown`, `DropDownButton` |
| QToolBar | `Rebar`, `Rebar.Band`, `Gripper[Vert]`, `Chevron[Vert]`, `Toolbar.Separator[Vert]` |
| QScrollBar | `Scrollbar.ArrowBtn`, `ThumbBtn*`, `Gripper*`, `Lower/UpperTrack*`, `SizeBox` |
| QTabBar / QTabWidget | `Tab.TabItem*`, `TopTabItem*` (selected), `Tab.Pane`; `Tab.Body` for dialog pages |
| QProgressBar | `Progress.Bar[Vert]`, `Chunk[Vert]` |
| QSlider | `Trackbar.Track[Vert]`, `Thumb*` by tick position, `Tics[Vert]` |
| QSpinBox | `Spin.Up/Down` |
| QComboBox | `ComboBox.DropDownButton`, with an `Edit` frame |
| QLineEdit | `Edit.EditText` |
| QHeaderView | `Header.HeaderItem` |
| Tree expander | `TreeView.Glyph` |
| QStatusBar / QSizeGrip | `Status.Pane`, `GripperPane`, `Gripper` |
| QMdiSubWindow, dock titles | `Window.SmallCaption`, `SmallFrame*`, `Mdi*Button`, `SmallCloseButton` |
| QMenu, QMenuBar, QToolTip | Unthemed on XP: system colours |

Sizes come from the theme: `GetThemePartSize` (true, draw, min),
ContentMargins for padding, SizingMargins only for 9-slicing, and the
look's metrics for scroll bars, captions and fonts.
