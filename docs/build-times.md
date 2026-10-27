# Build times

How long each part of the build takes, measured, so caching decisions (CI
especially) rest on numbers. Wall-clock times; "cold" means nothing built
yet (downloads already present unless noted).

## Machines

| Name | CPU | Cores | RAM | OS | Compiler |
|---|---|---|---|---|---|
| zettai | Intel i7-10610U @ 1.80 GHz (laptop) | 4 cores / 8 threads | 16 GB | FreeBSD 15.1 | Clang 19.1.7 (llvm19) |

The scripts run at the lowest priority, one compile per hardware thread but no
more than one per GB of memory free when they start (`cmake/jobs.sh`; `NICE`
and `JOBS` override). So a busy desktop gets fewer jobs, and timings taken
while the machine was in use are slower: rows say so. Before 2026-10-21 they
ran 3 (the Linux build and its SDK) or 4 (native fork builds), so older rows
here used half of zettai.

## `./build.sh linux`

| What | Machine | Time | Notes |
|---|---|---|---|
| Nothing changed | zettai | 2 s | SDK checks, Ninja no-op, ABI check |
| App and both styles, from scratch (SDK ready) | zettai | 1 min 51 s – 2 min 1 s | 48 compiles over the two Qt majors |
| Reconfigure + sysroot reassembly + app | zettai | 5 min 17 s | after an SDK script change |
| Qt 6.10.2 qtshadertools, host, `-j8` | zettai | 1 min 53 s | through the SDK script; Firefox open |
| Qt 6.10.2 qtdeclarative, host, `-j8` | zettai | **27 min 41 s** | Firefox open, otherwise unused |
| Qt 6.10.2 qtwayland, expat, wayland-scanner 1.24.0, pkgconf 3.0.7 | zettai | 4 s, 4 s, 1 s, 2 s | |
| Host tools already built (repeat run) | zettai | 3 s | Ninja finds nothing to do; nothing reinstalled |
| A series' downloads (~480 Arch packages) | zettai | ~6 min | 6.7's, over a home connection; cached afterwards |
| A series' sysroot, assembled, fixed up and checked | zettai | 43–45 s | 6.6 (478 packages), 6.7 (496) |
| KConfig's compiler, host | zettai | 7–9 s | |
| A series' whole SDK, nothing new (repeat run) | zettai | ~3 s | |
| Host build of the xplasma CLI (`XPLASMA_HOST_TOOL`) | zettai | 2 min 23 s | against the SDK's Qt 6.8.3, `-j8` |
| One series' four forks, cross-built and checked | zettai | 4 min 25 s – 5 min 2 s | 6.6, 6.7, 6.8; sources fetched and patched included |
| All of the above, every series, SDK ready | zettai | **14 min 24 s** | |
| Everything but downloads, from scratch | zettai | **22 min 26 s** | Qt 6.8.3's whole qtbase for the host (link-checked), Qt 5's moc, the base sysroot, app and styles; resolver runs alongside |

## Experiments

Numbers from work not (yet) in the build, kept for comparison.

| What | Machine | Time | Notes |
|---|---|---|---|
| Qt 6.12.0 qtbase, whole host build, at `-j4` | zettai | steps 139–696 of 1941 in 8 min 16 s (67 steps/min) | interrupted and resumed; then switched to `-j8` |
| … the same at `-j8` | zettai | 461 steps in 5 min 21 s (86 steps/min) | 1.3× `-j4`: hyperthreads |
| Qt 6.12.0 qtbase, whole host build, from scratch, `-j8` | zettai | **16 min 26 s** (30 s configure) | 1525 steps; every host library and platform feature off, so it links only to FreeBSD's base system |
| Qt 6.12.0 qtshadertools, host, `-j8` | zettai | 1 min 30 s | 77 steps |
| Qt 6.12.0 qtdeclarative, host, `-j8` | zettai | **26 min 10 s** | 3849 steps: the biggest single piece |
| expat 2.9.0 + wayland-scanner 1.26.0, host | zettai | 5 s | |
| kconfig_compiler (KConfig 6.31.0), host | zettai | 7 s | |
| Arch 2026-10-16 snapshot: 422 packages for Plasma 6.8 | zettai | ~7 min download | 390 MB compressed, 1.2 GB unpacked; first attempt at a package set, not trimmed |
| plasma-workspace 6.8 configure (cross) | zettai | ~1 min | |
| systemtray + notifications forks (cross), `-j8` | zettai | **4 min 24 s** | 250 steps; Clang 19, Rocky's GCC 11 runtime, Arch's KF 6.31 and Qt 6.12 |
| taskmanager + panel forks (cross), `-j8` | zettai | 15 s | 40 steps, after the above (shared pieces already built) |
| Qt 6.11.2 qtbase, host, from scratch | zettai | 26 min 17 s | **machine busy**: ran alongside the sysroot assembly and a desktop session; compare 16 min 26 s for 6.12 idle |
| Qt 6.11.2 qtshadertools, host | zettai | 3 min 41 s | busy (as above) |
| Qt 6.11.2 qtdeclarative, host | zettai | ~52 min | **not comparable**: half at nice 20 while the desktop was in use, half at nice 5 |
| Qt 6.11.2 qtwayland, host | zettai | 1 s | the scanner tools come with it; nothing else is built |
| all four forks against Qt 6.11 (cross), nice 5 | zettai | 4 min 14 s + 21 s | workspace's 250 steps, then desktop's |
| Plasma 6.8 sysroot, assembled from scratch | zettai | 7 min 57 s | 427 packages (Arch KF/Plasma 2026-10-16, Qt 6.11.2 from 2026-09-30) on Rocky's base, fix-ups and guard included; mostly downloading the Qt 6.11.2 packages, the rest were cached |
| `./build.sh linux` + `./package.sh linux`, after an app-only change | zettai | 3 min 27 s | incremental: the SDKs and forks cached; Setup, editor and CLI relinked |
| `./build.sh linux`, nothing changed (before) | zettai | 68 s | ~58 s of it CMake re-running in all six fork trees: the SDK step rewrote each series' tools.cmake every run; ~7 s re-hashing ~1000 cached downloads |
| `./build.sh linux`, nothing changed (after) | zettai | **5 s** | tools.cmake replaced only when it changes; a download hashed once, again only if its size or time changes |
| `./build.sh native 6.7`, nothing changed | zettai | 20 s → **2 s** | the fork trees configured once per pinned source, not every run |
| Plasma 6.8 forks from scratch (cross: all four), Plasma 6.8.0 | zettai | ~6 min | `./build.sh linux` total 7 min 34 s; 6.6 and 6.7 untouched |
| host Qt 6.11.2 trimmed to what the build tools need: qtbase / shadertools / declarative | zettai | 21 min / 4 min / 16 min | `-j3`, nice 5 (jobs.sh's count with the memory then free), so not comparable with the `-j8` idle times above. Build steps are: qtbase 1147 (full: 1508), qtshadertools 77 (77), qtdeclarative **591 (3664)**: 1815 in all against 5249, −65% |
| Plasma 6.8 widgets against that trimmed Qt 6.11.2 | zettai | 6 min 15 s + 45 s | output the same as against the full Qt: 875 generated files identical but for their tree's path; the plugins differ only in their build path and rcc's file times |
| the SDK's host Qts switched to trimmed, in `./build.sh linux` | zettai | 6.8.3 qtbase ~11 min; 6.10.2 qtbase + shadertools ~10 min, qtdeclarative ~8 min; 6.11.2 qtbase ~12 min, qtdeclarative ~11 min | `-j3`, nice 5; some objects carried over from the untrimmed builds, so a true cold start is a little longer. 6.8.3 keeps Widgets and Network (the host CLI links the app's library) |
| every series' widgets rebuilt against the trimmed host Qts | zettai | 6.6 ~6 min, 6.7 ~5½ min, 6.8 ~3 min | `-j3`, nice 5; configured afresh (no build RUNPATH). The next run still recompiled ~120 objects once (4½ min); after that a no-op is 5 s again |
| `./build.sh linux` + `./package.sh linux`, after a day of app changes (a new program, xplasma-service) | zettai | 7 min 55 s | 2026-10-23; SDKs and forks cached, the app's objects mostly rebuilt |
| `./build.sh linux`, the core library changed (every app object relinked) | zettai | 12 min 59 s | 2026-10-23; the window decoration's switch-over |
| `./build.sh linux`, one app file touched (before) | zettai | 3 min 29 s | 2026-10-23; ~2 min of it host Qt 6.10.2 configured twice: Plasma 6.6's and 6.7's SDKs share it and each configured its own wayland-scanner into it, so each undid the other every build, and their forks re-ran CMake after |
| `./build.sh linux`, one app file touched (after) | zettai | **37 s** | host Qt built with one wayland-scanner every series shares (host-tools.sources); the first build after the change 7 min 25 s, settling |
| `./build.sh linux`, one app file touched, the forks' own build tool | zettai | **15.7 s** | the forks step runs xplasma-forktool (the catalogue and the patching, Qt Core only) instead of the whole CLI, which rebuilt the app library for this host on every app change |
| `./build.sh linux`, the core's Classic drawing and the style changed | zettai | 2 min 39 s | 2026-10-24; the core library, both styles, the decoration and every app program rebuilt and relinked |
| `./build.sh linux`, the style and three app files changed | zettai | 2 min 6 s | 2026-10-24; with the XP VM running alongside |
| `./build.sh native 6.7`, the tint (core, style, decoration, app) | zettai | 2 min 24 s | 2026-10-24; Qt 6 and Qt 5 trees |
| `./build.sh linux`, after a native build of the same change | zettai | 48 s | 2026-10-24; a CMake change: Qt 5's tree reconfigured |
| `./build.sh native 6.7`, a task manager patch (Task.qml, main.xml) and an app file | zettai | 20 s | 2026-10-25; the fork's rcc and one plugin relinked |
| `./build.sh linux`, a day of changes (core, app, patches for every series) | zettai | 7 min 43 s | 2026-10-25; two test VMs running alongside |
| `./build.sh linux`, core and app fixes after that | zettai | 3 min 49 s | 2026-10-25 |
| `./build.sh linux`, one editor file | zettai | 21 s | 2026-10-25 |
| `./build.sh linux` + `./package.sh linux`, a day of changes (core, style, decoration, app, Start menu) | zettai | 10 min 14 s | 2026-10-26; the release-6 test build |
| `xplasma apply "Windows XP"`, re-applied, XPlasma's own window decoration | openSUSE VM (Plasma 6.8) | 63.8 s | 2026-10-23; a runtime, not a build. No before figure: Aurorae's apply had a fixed 2 s wait and up to 10 s of polling KWin, now one query, but the old binaries were overwritten before they were timed |
