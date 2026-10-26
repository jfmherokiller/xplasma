# Caption buttons: how XP lays them out

Measured 2026-10-25/26 on the XP SP3 reference VM at 96 DPI. Luna and Aero
Vista were both applied and captured; Aero Vista needed a VM that accepts
unsigned styles (see "Loading a third-party style"). The
probes are `frame` (a real window: user32's hit rectangles, uxtheme's part
sizes, and a capture of the non-client area) and `partat`/`part` (a part
drawn into a rect, over black and white).

The window manager computes the rectangles; **uxtheme does not lay the buttons
out**. uxtheme draws the background and the glyph into the rect it is handed.
Everything below is a property of the rects the WM passes, measured on real
windows.

## 1. The drawing rect

The WM gives each caption button a **drawing rect**:

```
width  = SM_CXSIZE - 2 * SM_CXEDGE
height = SM_CYSIZE - 2 * SM_CYEDGE
top    = frame + SM_CYEDGE
right  = W - frame - SM_CXEDGE
left   = right - width - (2 * SM_CXEDGE) * k     (k = number of buttons to its right)
```

On this VM `SM_CXEDGE = SM_CYEDGE = 2`, so the familiar numbers are:

- width `SM_CXSIZE - 4`, height `SM_CYSIZE - 4`;
- top/right inset `frame + 2`, buttons `2 px` apart.

The `-4` is the two 2-px edges; the `+2` inset and `2-px` gap are one edge.
That is the classic caption layout, not a uxtheme rule.

Measured drawing rects:

| style / window | close | max/restore | min |
| --- | --- | --- | --- |
| Luna, 400 x 300: `SM_CXSIZE 25`, `SM_CYSIZE 25`, frame 4 | `[W-27,W-6)` 21 | `[W-50,W-29)` 21 | `[W-73,W-52)` 21 |
| Aero Vista, 300 x 200: `SM_CXSIZE 50`, `SM_CYSIZE 25`, frame 4 | `[W-52,W-6)` 46 | `[W-100,W-54)` 46 | `[W-148,W-102)` 46 |
| Aero Vista, 600 x 200 | `[W-52,W-6)` 46 | `[W-100,W-54)` 46 | `[W-148,W-102)` 46 |

All start at y 6 and are 21 tall.

**Where `SM_CXSIZE` comes from.** Aero Vista sets no `CaptionBarWidth` (none
of its variants do, and its `.theme` says `iCaptionWidth = 18`), and neither
does Luna. Under a visual style the width follows the close button's
background art in proportion (one frame of it), as WackyIdeas found by
measuring many styles ("Calculating the dimensions of a Windows XP Caption
Button", 2025):

```
width = round_half_up(art.width / art.height * SM_CYSIZE - 4)
```

Luna's 21 x 21 art at 25 gives 21; Aero Vista's 24 x 12 gives 46, the 46
measured above (and `SM_CXSIZE` 50 = 46 + 4). Every button gets the close
button's width.

**Close is not drawn in a different rect.** All four buttons have the same
width and height. The *hit* rectangles user32 reports are the drawing rects
expanded by 1-2 px:

| style | close hit | max hit | min hit |
| --- | --- | --- | --- |
| Luna | `[W-28,W-4)` 24 | `[W-50,W-28)` 22 | `[W-74,W-52)` 22 |
| Aero Vista | `[W-53,W-4)` 49 | `[W-100,W-53)` 47 | `[W-149,W-102)` 47 |

The close's hit box is wider because it grows to the frame edge and covers its
gap; that is hit padding, not drawing size. The drawing gap between close and
max is 2 px like every other gap; the hit boxes close it up.

Earlier versions of this document mistook the hit rectangles for the drawing
rects and the `-4` for a universal rule. Aero Vista disproves that: its
drawing rect is 46 x 21, its close glyph is 44 x 18, and its background is
24 x 12.

## 2. What fills the drawing rect

- **Background**: drawn into the whole drawing rect according to the part's
  `SizingType` (Luna's and Aero Vista's are Stretch). At Luna's default
  metrics the drawing rect happens to be the same 21 x 21 as the bitmap, so it
  looks true-size; at `SM_CYSIZE 35` the same 21 x 21 bitmap was stretched to
  31 x 31. The background never sets the rect.
- **Glyph**: drawn at its own pixel size when it fits (Luna 13 x 13 at
  96 DPI, Aero Vista 44 x 18), centred in the content rect; if the room is
  too small and the part scales (`UniformSizing`, `TrueSizeScalingType`), it is
  scaled instead. `UniformSizing` keeps the aspect; it does not change the
  drawing rect.
- `ImageSelectType = Size` chooses the highest-numbered `ImageFileN` that fits
  the content rect (its `MinSizeN`, else its natural frame). At 96 DPI Luna's
  17 x 17 content chooses the 13 x 13 `CloseGlyph`, not the 6 x 6
  `ImageFile1`, even though `MinDpi1 = 96`.

## 3. The glyph's room

The glyph is aligned in the **content rect = drawing rect inset by
ContentMargins**, in the INI order **left, right, top, bottom**. There is no
clamping: negative values inflate the rect beyond the drawing rect.

Measured with Aero Vista (`GetThemeBackgroundContentRect`):

| part, 21 x 21 drawing rect | ContentMargins | content rect |
| --- | --- | --- |
| close | -9, 0, -8, -4 | -9, -8, 21, 25 |
| max | -8, -6, -4, 0 | -8, -4, 27, 21 |
| min | 4, -18, -4, 0 | 4, -4, 39, 21 |

At the real Aero Vista close drawing rect (46 x 21 at x = W-52, y = 6) the
content rect is `(W-61, -2, W-6, 31)`: 55 x 33. The 44 x 18 glyph centres
there at `(W-56, 5)`. The captured red body is at `[244,286)` x `[5,22)` in a
300-wide window, i.e. `W-56`, y 5. Max's 26 x 18 glyph lands at `(W-91, 5)`
and min's at `(W-127, 5)`, matching the capture.

Negative margins therefore move the glyph and let it leave the drawing rect;
they do not grow the drawing rect or its hit box.

## 4. Clipping

- A direct `DrawThemeBackground` clips background and glyph to the rect it is
  given. `partat` confirmed this: nothing was drawn outside the supplied rect.
- A real caption does not clip the glyph to the button's drawing rect. The
  Aero Vista close glyph's left edge is `W-56` while its drawing rect starts at
  `W-52`: it is 4 px outside, across the 2-px inter-button gap, and is
  visible there. It is covered where the next button paints, not clipped.
- So the effective clip for a caption glyph is **the caption or the window**,
  not the button. Which of the two is the outer bound is not confirmed yet;
  the capture only proves it is larger than the drawing rect.

## 5. `Offset` and `OffsetType`

The caption path does **not** read them. Aero Vista's copy was edited from
`+25/+49/+73` to `+55/+79/+43`, applied, and captured: the drawing rects and
the glyph positions were byte-identical to the unedited style. Luna's
negative `-25/-49/-73` likewise do not describe any measured rect; they assume
a 24-px pitch where the WM uses 23.

`GetThemePosition` still reported the edited values, so the style was
loaded; the caption simply doesn't ask for them. They're data any program
can read (`TMT_OFFSET` 3401, `TMT_OFFSETTYPE` 4008), not layout input.

## 6. Paint order

A test style shifted the Aero Vista close glyph 45 px left so it overlapped
the max glyph. The capture shows the max button's face and glyph drawing
**over** the red close pill: close is painted first, max after it. (The
likely loop order is close, max/restore, min, help; only close-before-max is
confirmed. Min/help order is unconfirmed.)

The overlap also shows the clip result above: the close pill's parts outside
max's face stay visible until max paints, so the button-by-button painting,
not a clip to the close rect, is what hides them.

## What this means for XPlasma

The window decoration (`src/decoration`) and the style's title bar (the
Properties sample, MDI windows) both follow this: `decorationLayout()` gives
the `SM_CXSIZE - 4` by `SM_CYSIZE - 4` rect, `Renderer::overflowing()` draws
the background into it and the glyph in its content rect without clipping
to it, and the buttons are painted close first. `Offset`/`OffsetType` stay
unread. The title ends 2 px short of the leftmost button's drawing rect.

The decoration hit-tests on the drawing rects, so a click lands up to 2 px
differently from user32's padded hit rects at the edges.

Still unconfirmed: whether a glyph is bounded by the caption or the whole
window, and the order of min and help.

All of it is XP's default, not fixed: a style or xplasmarc's overrides can
set the buttons' order and side, gaps, inset, icon size, title gaps, each
button's size and whether its glyph is clipped, through `XPlasma*`
properties on the Window class (listed in `src/core/window.h`), and the
title's alignment through the caption's own `ContentAlignment`. The
decoration reads them on every reconfigure, so a change needs no relog.

## Loading a third-party style

Stock XP opens only Microsoft-signed styles, so Aero Vista was measured in a
VM session whose uxtheme had been patched to accept unsigned ones (undone by
a reboot). UXTheme Multi-Patcher's patch alone didn't reach the measuring
process.
