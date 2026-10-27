# Start menu: where XP puts the user picture

Measured on XP SP3's own Start menu at 96 DPI with Luna. The pane is the
`StartPanel.UserPane` band (380 x 64 in Luna). The picture frame is the
`StartPanel.UserPicture` part (part 10); the picture itself is the account
BMP, not a theme image.

## The rule

Let `m` be the ContentMargins of `StartPanel.UserPicture` (left, right, top,
bottom), `paneH` the user pane's height, and the target box 48 x 48 (see the
alternate below).

```
frameW = 48 + m.left + m.right
frameH = 48 + m.top + m.bottom
dy     = (paneH - frameH) / 2          // integer, may be negative in the paint
frame  = (dy, dy) .. (dy + frameW, dy + frameH)

// source picture w x h, fitted into the 48 x 48 target without cropping
if h < w:  sw = 48;                  sh = 48 * h / w
elif w < h: sw = 48 * w / h;         sh = 48
else:       sw = 48;                 sh = 48

image  = (dy + m.left + (48 - sw) / 2,
          dy + m.top  + (48 - sh) / 2) .. (+ sw, + sh)
nameX  = dy + frameW + 2 * SM_CYEDGE       // the user-name static's left
```

The name static gets the rest of the pane's width and the pane's full height.
The picture is painted after the frame; the frame is painted after the user
pane background. The frame part is only drawn when `frameW x frameH` differs
from the 48 x 48 target (i.e. when the margins are not all zero).

Luna's numbers: margins `8, 6, 8, 6`; pane 380 x 64; `dy = (64 - 62) / 2 = 1`;
frame 62 x 62 at `(1,1)`; picture 48 x 48 at `(9,9)`; name at x 67.

The 48 is the account picture's box, not the UserPicture bitmap's size: Luna's
`UserTileBackground.bmp` is 55 x 55 and is stretched to the 62 x 62 frame.

## What was measured

Luna Start menu, user pane origin `(0,260)`:

| account BMP | fitted image | measured rect (screen) |
| --- | --- | --- |
| 48 x 48 | 48 x 48 | `(9,269) .. (57,317)` |
| 96 x 24 | 48 x 12 | `(9,287) .. (57,299)` |
| 24 x 96 | 12 x 48 | `(27,269) .. (39,317)` |

The wide and tall cases confirm the fit-and-centre step; the frame stays
62 x 62 and the uncovered part of its content area shows the
`UserTileBackground` fill.

## The source picture

The Start menu loads
`%AllUsersProfile%\Application Data\Microsoft\User Account Pictures\<user>.bmp`
(`C:\Documents and Settings\All Users\Application Data\Microsoft\User Account
Pictures\Administrator.bmp` here). Replacing that file and restarting explorer
changed the Start menu picture.

## Checked against a fan style

XP Live Bluerise (margins `258, -258, 20, -24`, pane 375 x 90) gives a
48 x 44 frame, `dy = 23`, and the picture at `(281, 43)`; its author's
screenshot on real XP shows it at `(281, 41..42)` from the panel's corner.

## Where the pane's art is transparent

Aero Vista (pane 340 x 90, its art transparent but for a glass frame on the
right and the panel's top edge) on XP, 2026-10-26: the picture at
`(246, 276)` on screen, 48 x 48, inside the art's glass frame -- `dy = 23`
puts the pane's top at y 234 -- and **no user name at all**, where by the
rule it would be centred at about y 279, x 75: over the transparent art,
with only the wallpaper there. XP's Start panel is a window shaped by its
art, so what falls outside the art's opaque pixels isn't shown. XPlasma cuts
the pane's contents (picture, name, its shadow) to the art the same way;
Luna's pane, solid behind them, is unaffected. (Captures:
`~/Documents/xplive-captures/aerovista-username*.png`.)

## XPlasma

The Start menu's current `userPictureX = 7`, `userPictureY = 4` provisional
values are not this rule. For Luna the frame is at `(1,1)` and the picture at
`(9,9)`, derived from the pane height, the UserPicture ContentMargins and the
48 x 48 target. The frame is the `UserPicture` part stretched to
`48 + margins`; the avatar is the account BMP aspect-fitted inside it.
