# Wishlist

What we'd like XPlasma to have, in one place. Add to it freely; move an item
to **Done** (with the date) when it lands. Bugs and measured differences from
XP go in NOTES.md instead; the plan for the big phases is PLAN.md.

## Doing

## Wanted

- **Other sound schemes** (the user's idea: a small rock band recording a
  whole XP sound theme).
- **Flatpak's Qt 5 apps** (KDE runtime 5.15): the Qt 5 plugin as the same
  kind of extension, if its runtime's extension point takes it.
- **GTK 2 apps** (a pixmap-engine gtkrc), if any still matter.
- **Looks on ATProto** (the user's idea): a look's adjustments (tint and
  overrides, already plain data) published as records under a lexicon like
  `fyi.hotsocket.xplasma.look`, browsed and applied from Properties; cursor
  bundles alongside.
- **Apps' palette live** while Advanced edits a visual style's system
  colours (today it follows on Apply, with KDE's colour scheme).
- **Theme packs** (the user's idea, cursor bundles grown up): `.themepack`,
  Windows 7's CAB of a `.theme` and what it uses, written by Export on the
  Themes tab and opened by XPlasma (Windows' own packs too) into
  `XPlasma Files/`. Pointer schemes are already kept as XP's cursor packs
  (a folder: the cursors and an install.inf), so a pack carries one as is.
- **Styler toolbar skins** (2026-10-26): TGTSoft Styler's skins for
  Explorer's toolbars, which fan themes such as XP Live Bluerise were made
  with (its reference shot's toolbar: arrow-shaped Back/Forward, skinned
  Tree / Thumbnails / Tile buttons). Read from the user's files like the
  styles, drawn by the Qt style on every app's toolbars, carried in a
  `.themepack`. First step: look inside a skin that came with a theme.
- **A style workbench** (the user's idea, 2026-10-26, for a Minecraft style
  with an emerald Start button): a separate tool watching a folder -- a
  style's INI and its PNG/BMP art -- and redrawing on every save, every part
  by the core's renderer (`xplasma-gallery`'s sheet, grown up), optionally
  live on the desktop as Advanced's previews are; and a `.msstyles` writer
  to pack the folder into a style to share. Makes styles on Linux at all.
- **Icon packs** (the user's idea, 2026-10-27), to be worked out: which
  kinds (Stardock IconPackager's packs, folders of `.ico` files, a
  `.theme`'s own `[CLSID\...\DefaultIcon]` entries), where they're kept
  (beside the other folders in `XPlasma Files/`), and how one goes with a
  theme and a `.themepack`.
- **Vista visual styles** (the user's idea, 2026-10-28; Vista over 7, the
  prettier of the two). A big new layer, after XP's are done:
  - The format: Vista's `.msstyles` keeps its properties as typed binary
    records and its art as PNG strips, not XP's INI; 7 kept it. Read from
    libmsstyle's published source (msstyleEditor's), not Windows binaries.
    First step: a spike reading Vista's `aero.msstyles` into `src/core`, to
    see how much of the renderer carries over.
  - Glass is DWM's, not the style's: KWin's blur and contrast behind the
    decoration and taskbar, tuned to Vista's by measurement. That needs a
    Vista that composites (VirtualBox's WDDM 3D driver, or real hardware).
  - The shell: Vista's taskbar, Start menu and orb (its Start menu is
    two-column like XP's, so the closer of the two).
  - Vista vs. 7, from a Reddit comment, checked 2026-10-28:
    - Sourced (Wikipedia's "Windows Aero", Windows 7 section; it may be
      where the comment came from): 7 blends the colour multiplicatively,
      the multiplication falling as intensity rises, so it's duller than
      Vista's over dark backgrounds at low intensity; Vista's frame outline
      is cyan on the right and bottom, 7's white all round. The glass
      recreations agree on the blend: DWMBlurGlass got Vista's look from
      its older non-multiplying shader, 7's from the multiplying one.
    - Not found anywhere: 7's reflections having a blurred texture,
      different active/inactive opacities, a dimmer inactive corner glow,
      and the taskbar taking the active (7) vs. inactive (Vista) colour.
      The art claims can be checked in the files themselves, without
      measuring: the frame's pictures are in the style (below).
  - Where the frame lives: `aero.msstyles`' `DWMWindow` class, one image
    atlas (`IMAGEATLAS`) with each part an `ATLASRECT` in it -- frames,
    buttons and glyphs per DPI, shadows, the corner highlight (part 34)
    and the side highlight (part 43); Vista's atlas has a right-hand
    corner highlight that 7 drops for a mirrored left one (msstyleEditor's
    wiki; OpenGlass and DWMBlurGlass issues). The `Window` class is Aero
    Basic's opaque frame.
  - What only DWM knows: the blur radius, tint weights, reflection texture
    and default opacity were never published (libwinui's Aero page). The
    colorization registry values (`ColorizationColor`, `...Afterglow`,
    three balances, `...GlassReflectionIntensity`) are named and described
    by users; the recreations (DWMBlurGlass, OpenGlass) publish how they
    blend them, a starting point to check against a real Vista's glass.
  - libwinui.com/background/themes/aero is a careful reference for
    Aero's colours, fonts, metrics and the Basic tier.
  - Assets from the user's own Vista media, as with XP.
- **Real rendering in the editor's previews** (`xplasma-render`).
- **Plasma 6.5 builds**, if a distribution still ships 6.5.
- **A Plasma 6.7 build for Qt 6.10**, if a distribution turns up with that pair.

## Not wanted

- **Pushing GTK further** (the user, 2026-09-25): no XP captions on
  libadwaita's or GTK's own title bars, no reshaping of libadwaita's rounded
  cards and spacing. GTK stays at XP's controls and colours: going further
  fights libadwaita's own design and comes out uglier.
- **Dark mode** (the user, 2026-09-24): XPlasma doesn't try to follow
  Plasma's dark mode or its switch; XP had none.
- **Tool windows' small captions** (2026-10-24): can't be done properly.
  KDecoration3 tells a decoration nothing of a window's type -- no tool or
  utility flag -- so telling a palette from a dialog would be guessing.
  For the record, measured on XP (Paint's floating Tool Box, Windows
  Classic): a 15px caption (`smCaptionHeight`) and its face row; bold title
  text; a 10 x 11 close button (the small caption's width less 2, height
  less 4) whose glyph is Marlett by the caption buttons' own rule.

## Done

- XP's Advanced Appearance on visual styles (the user's idea): art turned
  toward a picked colour per item, active and inactive apart; system
  colours, sizes and fonts overridden; live in every window over D-Bus
  (2026-10-25). Underneath, per-part tints and property overrides as data.
- XPlasma's colour picker (from the user's slider mockup): LCh strip
  sliders, hex, XP's custom colour wells, in place of Qt's (2026-10-25).
- Every Plasma wallpaper position by short name: Fit, Fill, Tile Across,
  Tile Down beside XP's three (2026-10-24).
- Classic's glyphs from the user's own Marlett (caption buttons, check
  marks, radio buttons, menu bullets and arrows), not copied into our
  source; with it, Classic's Help button (2026-10-24).
- XPlasma's own window decoration, in place of Aurorae: XP's title text
  shadow on Plasma 6.7 and newer, dialogs with only Close, and looks
  switched on the spot (PLAN.md §5) (2026-10-23).
- GPL-3.0-or-later (the user's choice), with the third-party notices
  (libarchive, bzip2, KDE's widgets) shipped beside it; XPlasma Properties'
  About tab: release, copyright, licence and notices, this computer's
  details to copy into a bug report, Microsoft's trademarks disclaimed
  (2026-09-25).
- One XPlasma Properties (the user's idea): Display Properties' tabs,
  Pointers and Sounds in one dialog, in the app menu and on the desktop's
  right-click menu. XP's Volume tab dropped: Plasma's audio settings do the
  same (2026-09-25).
- Window sounds: XP's Open program, Close program, Minimize, Maximize,
  Restore Up and Restore Down, in the Sounds tab's list, played by
  XPlasma's Start button from Plasma's task model (quiet in Windows
  Default, as XP had them) (2026-09-25).
- XPlasma's own update notifier (the user's idea): XP's Automatic Updates
  globe in the tray and its balloon, "Updates are ready for your computer",
  when project.ini's UpdatesUrl names a newer release; checked once a day at
  login; a declined version isn't shown again (2026-09-25).
- XP's sounds on with the first look applied, as XP had them from the
  start; `xplasma sounds off` is remembered (2026-09-25).
- Sounds and Audio Devices Properties, its Sounds tab: XP's Windows Default
  and No Sounds schemes (XP's registry defaults, its WAVs from the media),
  the user's own (Save As...), each event's sound picked from WINDOWS\Media
  or a file, played with the play button; applied as Plasma's sound theme,
  with the log-in, log-out, lock and unlock sounds turned on. First opened,
  Windows Default with Apply ready (2026-09-25).
- The installer (the user's design): XPlasma-Setup, a Windows Installer
  wizard that's a self-extracting archive -- downloads XP, takes its files
  out, installs XPlasma and XP's pointers, launches XPlasma; run again,
  repairs or removes. No look chosen or applied in it; no XP assets in it
  (2026-09-25).
- GTK 3 and GTK 4 apps in the XP look, libadwaita apps' controls too:
  a theme generated from the look, switched to on apply (2026-09-24).
- The unchecked check box in Plasma's popups as XP's box, and hover on
  check boxes as XP's hot rim (2026-09-24).
- Flatpak's Qt 6 apps in the XP style: an org.kde.KStyle.XPlasma extension
  per KDE runtime, installed by apply; a new look reaches running apps
  (qBittorrent, Prism Launcher, Elisa, DeckTuner checked) (2026-09-24).
- Extras... in Display Properties (the user's idea): the Start button's
  label, and its logo -- XP's flag, characters (an emoji), or a picture.
  Applied alone it only redraws the button (2026-09-24).
- XP's tray icons for the rest (the user's picks): Automatic Updates'
  green and yellow shields for system updates, Power Options' monitor
  with a moon for brightness, and a charging battery that keeps its level
  with XP's plug in its corner (2026-09-24).
- Plasma's own widgets on the taskbar (its clock, the keyboard layout)
  in the taskbar's white text (2026-09-24).
- The last of Plasma's popup controls: spin boxes' buttons as XP's up-down
  on its side; scroll bars seen live (the clipboard's popup, Fedora, thumb
  and hover track). The unchecked check box stays a small button: see
  NOTES.md (2026-09-24).
- The taskbar's text white again (the Plasma theme declares its API
  version) (2026-09-24).
- XP's controls in Plasma's popups: buttons, radio buttons, text fields,
  lists, progress bars, sliders, scroll bars, tabs; switches as XP's check
  box; XP's arrows (2026-09-24).
- XP tooltips (yellow, black border) and XP-coloured tray popups (2026-09-24).
- XP's account pictures in the Start menu for users without one (2026-09-24).
- "Click here to begin" over Start (2026-09-24).
- Date and Time Properties, from the clock (2026-09-24).
- Start menu shortcuts dragged onto the desktop, with XP's arrow (2026-09-24).
- Blinking notification icons, each to its own beat (2026-09-24).
- Plasma 6.3 to 6.7 and six distributions, systemd or not (2026-09-24).
