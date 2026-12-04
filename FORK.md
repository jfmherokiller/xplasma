# This fork: plan and state

`jfmherokiller/xplasma` is a fork of hotsocket's XPlasma
(`https://tangled.org/hotsocket.fyi/xplasma`, branch `trunk`). It keeps
XPlasma's rule, XP by default and XP's own files, and adds **opt-in** Plasma
features for accessibility and comfort, all in XPlasma Properties. Each
option defaults to XP's behaviour. This file is the place to pick up work;
upstream's own plan stays in PLAN.md, NOTES.md and WISHLIST.md.

## Working on it

- Remotes: `origin` is GitHub, and `main` is pushed straight to (no PRs).
  `upstream` is Tangled (fetch only; its push URL is disabled). Bring in a
  release with `git pull upstream trunk`.
- Build: `./build.sh native 6.8` (the series `plasmashell --version`
  reports). On Arch, the build also needs `extra-cmake-modules kdoctools
  plasma-wayland-protocols wayland-protocols intltool`.
- Iterate: `cmake --build build/native-qt6`, then the tests
  (`build/native-qt6/test-core`, `tests/app/test-app`,
  `tests/app/test-startmenu`, all with `QT_QPA_PLATFORM=offscreen`).
  `xplasma-edit --screenshots DIR` draws every Properties tab.
- Install: the Arch package, `cd packaging/arch && makepkg -si` (it builds
  `main` from GitHub, so push first). Then reapply the look from
  Properties (or `xplasma apply …`). Never also `./install.sh native` into
  `~/.local`: that makes a second, shadowing copy.
- Commits carry a `Co-Authored-By:` trailer when an AI did the work
  (AGENTS.md).

## Done

- **Arch packaging** (`packaging/arch/`): a PKGBUILD for `xplasma-git`
  built from this repo, with install, upgrade and remove messages, and a
  pacman hook on Plasma upgrades. `install.sh` has a `DESTDIR` mode. The
  in-tray update check is off (`UpdatesUrl` empty), and issues go to
  GitHub.
- **Taskbar and Start Menu tab** in XPlasma Properties
  (`src/app/editor/taskbartab.*`, `src/app/taskbaroptions.*`,
  `src/app/scripts/taskbar-options.js`). The options live in `state.json`
  under `taskbarOptions` and are put on the taskbar by every apply, so a
  reapply no longer undoes them:
  - **Group similar taskbar buttons** (XP's option: group by program, only
    when the taskbar is full).
  - **Hide inactive icons** with **Customize...** (choose which tray
    entries go behind the arrow).
  - **Notifications: XP balloons, or Plasma popups stacked above the
    taskbar.** No QML change: the notifications fork draws balloons only
    when the taskbar theme has `widgets/xp-notify.svg`. The option renames
    it to `.svg.off` and restarts the shell.
  - **Always show the power meter** (XP's Power Options setting): Plasma's
    battery widget, drawn with XP's batmeter art, pinned in the tray even
    on a desktop. Plasma hides it without a laptop battery, but it also
    reports a UPS (or wireless devices' batteries).
  - **Start menu search box** (`searchBox` in the Start plasmoid's config):
    a box under All Programs. Typing anywhere in the menu goes into it, and
    Plasma's launcher search (applications and System Settings) replaces
    the program list. Down moves into the results, Enter opens the first,
    and Escape clears, then closes. Covered by
    `TestStartMenu::searchBox`.

## Next

1. **Live-check what can't be scripted.** The options persist across a
   full reapply (verified: grouping, hidden tray icons, popups and bell,
   search box). Still untried by hand: typing into the Start menu search,
   Enter and Down in the results, and toggling each option from the tab's
   own Apply.
2. **Super key opens Start.** The Start plasmoid provides
   `org.kde.plasma.launchermenu`, so KWin's Meta should already open it.
   Verify it; if not, wire `activated` to toggle `expanded`.
3. **Appearance > Effects...** (XP's button, beside Extras...):
   - Font smoothing: "XP-crisp in desktop programs only" (what the user's
     `~/xp-theme-work/fix-fonts.py` does: one `prgname` whitelist rule in
     the generated fontconfig), "everywhere", or "nowhere". Generate it in
     `xptext.cpp` instead of patching after apply.
   - Reduce motion: follow Plasma's global animation speed for the menu
     fades and the caption animation.
4. **Dark mode** in Appearance: build a dark variant of the chosen style
   (the user's `~/xp-theme-work/dark/build.py`, adapted from XPlasma Plus,
   GPL-3.0-or-later). Shell art is kept, app controls are darkened, and the
   palette is per style.
5. **Keyboard and screen-reader pass** over the Start menu, All Programs,
   the tray and Properties (accessible names, focus order, visible focus).
6. **Do Not Disturb / notification history** reachable from the tray when
   balloons are on.
7. **Optional taskbar on every monitor.** Upstream converts each bottom
   panel; offer adding one per screen.
8. **New Plasma series:** when Arch moves past 6.8, bump `_plasma_series`,
   `_plasma_version` and the two tarball sums in the PKGBUILD from
   `src/app/overrides/forks.json` (once upstream has the series), and
   rebuild.

9. **System screens in the fork.** The boot (Plymouth: an Award-style
   BIOS POST of the PC, then XP's logo), login (SDDM) and splash screens
   live in the user's `~/xp-theme-work/system` for now, built from the
   ISO's art (and XPlasma Plus's SDDM QML). They could become a root
   helper behind a "Boot and login screens" option here, generated from
   the asset library rather than shipped (no Microsoft art in the repo).

## Not planned

- Anything that changes XP's look by default. New behaviour is always an
  option, off unless the user turns it on.
