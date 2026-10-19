# XPlasma

Windows XP visual styles, natively, on KDE Plasma. The sequel to xp2plasma.

Point it at a Windows XP `.msstyles` (Luna, Royale, Royale Noir, Zune,
Embedded, or any of the fan styles) and it themes the whole Plasma desktop from
it: window decorations, taskbar and Start menu, tray, fonts, colours,
wallpaper, icons, and **every Qt application's widgets**, drawn by a native Qt
style that reads the `.msstyles` itself.

**Status:** the style is done to the pixel against real XP (see PLAN.md and
NOTES.md). The app around it -- the XPlasma Properties editor, the generators,
setup and the CLI -- is C++/Qt 6 on the same core, rewritten from the Python
xp2plasma carried.

## Layout

| Path | What |
| --- | --- |
| `src/core/` | The `.msstyles` reader (PE, DIB, INI cascade, schema) and the renderer, pixel-exact against XP; `.theme` files and Windows Classic schemes (NONCLIENTMETRICS, LOGFONT). |
| `src/style/` | The Qt 5/6 style plugin, drawing every widget from the core. |
| `src/app/` | The app: the library under everything (archives, host programs, state, the theme library, the generators, apply and reset, setup), the `xplasma` CLI and the `xplasma-edit` editor (`editor/`). `data/schemes/` holds XP's 36 stock Classic schemes, decoded from its `HIVEDEF.INF` by `xplasma-schemes`. |
| `src/app/start-menu/` | XPlasma's Start plasmoid (`fyi.hotsocket.xplasma.start`): the Start button and XP's menu on Plasma's own application models. Only its data changes with the look. |
| `src/third_party/` | libarchive, built static and linked in (ZIP, RAR, 7z, TAR, XP's CAB-compressed files). |
| `src/tools/` | `xplasma-render` (oracle renders, `--export`), `xplasma-dump`, `xplasma-gallery`, `xplasma-probe`, and `xplasma-icons-sheet` (XP icon/toolbar contact sheets). |
| `tests/core/` | The core's unit test and fuzz targets, with their vectors. |
| `tests/app/` | QtTest for the app. |
| `tests/oracle/` | Dev tooling (Python) that holds the style against the Windows XP reference VM (`styles_matrix.py`, …). |
| `refharness/` | The programs that run inside the XP VM and dump what real uxtheme draws. |
| `containers/` | Build containers: the dev image (host-matched toolchain), the release image (oldest supported Qt), and one per Plasma series for `build-forks.sh`. |
| `project.ini` | The project's own settings: its release number (a whole number, one up per release: Setup offers Update over a lower one), its issue tracker, where it checks for a newer XPlasma, and the Internet Archive. The build writes them into `app/project.h`. |
| `docs/xp2plasma/` | xp2plasma's README and visual notes, kept for reference. |

## Building

The Linux dev and release builds run in podman, so the host needs no compiler.

```console
$ podman build -t xplasma-dev:3.8.1x -f containers/dev.Containerfile containers   # once
$ podman build -t xplasma-release:2  -f containers/release.Containerfile containers  # once

$ ./build.sh dev       # host-matched Qt, for iterating: build/dev-qt{6,5}/
$ ./build.sh release   # Qt 6.6.3 / 5.15.2: the portable, shipping build
```

### FreeBSD native build

On FreeBSD, build against the installed Qt and KDE Plasma libraries. In
addition to the Qt 5/6 and Plasma development packages, install the build
tools used here:

```console
# pkg install cmake ninja qt5-qmake qt5-buildtools kf6-extra-cmake-modules intltool
```

Then, as your desktop user:

```console
$ ./build.sh native
$ ./build-forks.sh 6.7       # use the series reported by plasmashell --version
$ ./build.sh native          # copy the new widget builds into build/native
$ ./install.sh native        # install into ~/.local
```

`build/native/` contains the installed tree before the last step. Set
`QT_MAJORS=6` for a Qt 6 only iteration; the full build also makes the Qt 5
style plugin. The native Plasma widget builds use this machine's Qt and KDE
libraries and need rebuilding after those libraries change.

Each installs into `build/<mode>/`: `bin/xplasma` (the CLI), `bin/xplasma-edit`
(XPlasma Properties), the style plugins in `lib/xplasma/qt{6,5}/styles/`, and
the launcher in `share/applications/`. The app is Qt 6 only; the style is built
for both majors. Nothing else is needed on the host: archives (the XP ISO, its
CAB-compressed files, the theme packs' ZIPs) are read by the linked-in
libarchive and XPlasma's own ISO 9660 reader.

A plugin built against Qt *6.N* loads into every Qt ≥ *6.N*, **provided** it
uses only public Qt API and binds nothing else to Qt (the 6.6.3 build runs on
the host's 6.9.1 and in PySide6's 6.11.2; the 5.15.2 build on 5.15.17).
`check-abi.sh` enforces that on every release build: no private Qt symbols, no
non-Qt symbol bound to a Qt version (the Qt Company's 5.15 binaries export sized
`operator delete`, which is why libstdc++ is linked first), only the plugin
entry points exported, glibc no newer than 2.34.

```console
$ QT_PLUGIN_PATH=$PWD/build/dev/lib/xplasma/qt6 build/dev-qt6/xplasma-probe --out /tmp/probe.png
$ QT_PLUGIN_PATH=$PWD/build/dev/lib/xplasma/qt6 dolphin -style XPlasma
$ XPLASMA_SAFE=1 …    # the plugin draws nothing of its own (classic only)
```

## Installing and running

The one file to hand out is `XPlasma-Setup`, a Windows Installer–style
wizard with XPlasma packed inside it (a self-extracting archive; nothing of
Windows ships in it: its look is XPlasma's own Classic drawing, its pictures
its own). Run, it downloads Windows XP from the Internet Archive (or uses the
copy already downloaded), takes out what XPlasma uses, installs XPlasma into
`~/.local`, installs XP's pointer schemes as cursor themes, and offers to
launch XPlasma. Choosing a look is XPlasma Properties' job, never the
wizard's. Run again, it repairs or removes XPlasma.

```console
$ ./build.sh release && ./package.sh     # build/XPlasma-Setup
```

From a checkout, for development:

```console
$ ./install.sh [dev|native|release] [PREFIX]    # default: dev into ~/.local
$ xplasma setup --download-media         # or --media PATH/TO/XP.iso (or its I386 folder)
$ xplasma check                          # whether this desktop can take the XP look (--json for Setup)
$ xplasma list                           # the styles, themes and Classic schemes it found
$ xplasma apply ~/.local/share/xplasma/assets/themes/Luna/Luna.theme
$ xplasma apply 'classic:Windows Standard'   # LOOK: a .msstyles[:VARIANT_INI], a .theme, or classic:SCHEME
$ xplasma reset                          # back to Plasma's own look
$ xplasma-edit                           # XPlasma Properties: Themes, Desktop, Appearance, Pointers, Sounds (also in the app menu)
$ xplasma-edit --date-time               # Date and Time Properties (double-click the clock)
$ xplasma-edit --sounds                  # ... opened on its Sounds tab: XP's sound schemes
$ xplasma-edit --check-updates --now     # XP's update globe, if project.ini's UpdatesUrl names a higher release number (run at login)
$ xplasma sounds 'Windows Default'       # or 'No Sounds', a saved scheme, or off (kept off by later applies)
```

From Plasma 6.5 on, Plasma builds some of its widgets (the tray,
notifications, the task manager) into their plugins, where a home-folder copy
can't stand in for them. XPlasma builds its own of those from Plasma's source,
one per Plasma series, using a container on Linux or the host on FreeBSD:

```console
$ ./build-forks.sh 6.6 6.7   # build/plasma/SERIES/out: the tray, notifications, task manager and panel per Plasma series
```

Apply installs the build that loads in the running Plasma, or refuses the
whole look if none does. After a Plasma upgrade to another series, a check at
login (`xplasma check-forks`, from XPlasma's plasma-workspace env script)
swaps in that series' build, or takes XPlasma's off so Plasma's own widgets
come back, before Plasma's shell starts.

Flatpak's Qt 6 apps are styled too: apply puts the style plugin into each
installed KDE runtime (6.x) as an `org.kde.KStyle.XPlasma` extension --
a plain folder under `~/.local/share/flatpak/extension`, nothing to build or
download -- and lets every app read the look (`~/.local/share/xplasma/active`,
read-only, through the user's global Flatpak override). A runtime installed
later gets it at the next login; reset takes both back out
(`src/app/flatpak.cpp`).

GTK 3 and GTK 4 apps get a generated theme (`~/.local/share/themes/XPlasma-*`,
on GTK's own Adwaita, with XP's controls as images XPlasma's Qt style draws),
switched to through Plasma's GTK settings; libadwaita apps, which ignore
themes, get the XP layer through `~/.config/gtk-4.0/gtk.css`
(`src/app/gtk.cpp`).

XPlasma adopts what xp2plasma already imported on a machine (the asset
library, saved schemes, the downloaded XP media) instead of fetching it again:
it moves them into its own places on first run, leaving symlinks behind
(`src/app/adopt.cpp`). Nothing Microsoft-copyrighted is in this repository.

The Start menu's **Turn Off Computer** opens XP's chooser: Stand By, Turn
Off, Restart, and Cancel. Hold Shift for Hibernate when supported. The art
comes from the user's XP media; KDE handles the chosen session action.
On X11, the desktop freezes and fades to grayscale, with keyboard and pointer
input held by the chooser until Cancel, Escape, or a power choice. The same
chooser runs on KDE Wayland using KWin screenshots and one LayerShellQt overlay
per monitor. Wayland builds need LayerShellQt development files; without them,
the chooser remains available without the desktop effect. Install the desktop
entries as well as the binary: KWin uses them to authorize screenshot access.
Compositor-reserved shortcuts remain under KWin’s control.
After updating an existing installation, reapply the look to generate the
new dialog assets and update the Start plasmoid.

## Tests

```console
$ build/dev-qt6/test-core                              # the core
$ build/dev-qt6/tests/app/test-app                     # the C++ app (run on the host to include the XP ISO)
$ build/dev-qt6/tests/app/test-startmenu               # the Start menu's QML, drawn offscreen
$ QT_QPA_PLATFORM=offscreen build/dev-qt6/tests/app/test-powerprompt  # shared power chooser
$ tests/app/plasmoid_smoke.sh THEME.json               # the Start plasmoid loaded by Plasma (host only)
$ QT_QPA_PLATFORM=offscreen build/dev-qt6/src/app/xplasma-edit --screenshots OUT   # every tab of the editor
$ tests/oracle/styles_matrix.py OUT                     # the style against real XP (needs refharness/vm.sh)
$ ./fuzz.sh [SECONDS]                                   # the core's parsers under libFuzzer
```

Tests that need the official styles or the XP media find them where setup
imported them, and skip when they are absent. Optional Python oracle tools use
`python3 -m venv .venv && .venv/bin/pip install -r requirements-dev.txt`;
the C++ contact-sheet tool below needs no Python packages.

To identify XP resources by eye, use the C++ contact-sheet tool (built with
the app; it reads your XP media through the same PE and bitmap decoders):

```console
$ QT_QPA_PLATFORM=offscreen build/native-qt6/src/app/xplasma-icons-sheet shell32.dll /tmp/icons.png 130-160
$ QT_QPA_PLATFORM=offscreen build/native-qt6/src/app/xplasma-icons-sheet shell32.dll /tmp/toolbar.png --bitmaps 214 216
```

The first sheet labels icon-group IDs; `--bitmaps` divides toolbar strips
into square glyphs labelled `resource:zero-based-cell` (for example `214:28`
is Explorer's Up button). Pass an XP DLL path instead of `shell32.dll` to
inspect a file outside the imported media cache. This is a dev tool and
isn't installed with XPlasma.

## CI

`.tangled/workflows/build.yml` runs only when manually triggered on `trunk`;
pushes do not start CI. It runs on Tangled's CI (a spindle, on its
microVM engine with Docker): the release image, `./build.sh release`, the
tests, Plasma's widgets (`ci/forks.sh`), `./package.sh`, then
optionally `ci/publish.sh` into a public Tigris bucket. Publishing is disabled
by default (`PUBLISH: "0"` in the workflow); set it to `"1"` to publish
every object at
`https://xplasma.t3.tigrisfiles.io/KEY` (`TIGRIS_PUBLIC_URL`):

| A manual run with publishing enabled | Goes to |
|------|---------|
| every one | `builds/COMMIT/XPlasma-Setup`, `builds/trunk/XPlasma-Setup` |
| with a `Version` not yet released | also `releases/N/XPlasma-Setup` and `SHA256SUMS`, `latest/XPlasma-Setup`, `latest.json` |

project.ini's `Notes` become latest.json's notes, which XPlasma's update box
shows. The builds of Plasma's widgets are kept in the
bucket (`cache/forks/`) under a hash of each series' patched source, image
and build script, so a series is only compiled again when one of those
changes; the series build side by side, sharing the machine's compile jobs.

Once, with the Tigris CLI (`npm install -g @tigrisdata/cli`, `tigris login`):

```console
$ tigris buckets create BUCKET --public
$ tigris access-keys create xplasma-ci --bucket BUCKET --role Editor
```

then the key's ID and secret into the Tangled repository's Settings → Secrets
as `TIGRIS_STORAGE_ACCESS_KEY_ID` and `TIGRIS_STORAGE_SECRET_ACCESS_KEY`,
`TIGRIS_BUCKET` and `TIGRIS_PUBLIC_URL` in the workflow, and in project.ini
`UpdatesUrl=PUBLIC_URL/latest.json` (and `IssuesUrl`, the repository's
issues).

A release, then: `Version` one higher and new `Notes` in project.ini,
committed and pushed.

## Licence

XPlasma is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version (`LICENSE`). Its files say so in their `SPDX-License-Identifier`
lines; the QML snippets pasted into KDE's own files (`src/app/overrides/`,
those without the line) are under the same terms.

What its programs carry from others -- libarchive, bzip2, and the builds of
KDE Plasma's widgets under their own licences -- is listed with their notices
in `THIRD-PARTY-NOTICES`, installed beside the licence in
`share/licenses/xplasma/` and viewable from XPlasma Properties' About tab.

Windows and Windows XP are trademarks of Microsoft Corporation, which neither
makes nor endorses XPlasma. XPlasma includes none of Windows' files: it takes
what it uses from the user's own Windows XP CD image.
