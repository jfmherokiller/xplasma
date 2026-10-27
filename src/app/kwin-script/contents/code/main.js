// SPDX-License-Identifier: GPL-3.0-or-later
// XPlasma's windows (XPlasma Properties, Date and Time Properties, ...) take
// their modal dialogs with them when they move -- the apply progress, Save
// As... A window can't move another on Wayland; KWin can. Only XPlasma's:
// every other application's windows are left as they are.

function ours(window) {
    return (window.desktopFileName || "").startsWith("fyi.hotsocket.xplasma");
}

function follow(window) {
    if (!ours(window) || window.transient)
        return;
    let last = window.frameGeometry;
    window.frameGeometryChanged.connect(() => {
        const now = window.frameGeometry;
        const dx = now.x - last.x, dy = now.y - last.y;
        // (A move, not a resize from the left or top edge.)
        const moved = (dx || dy) && now.width === last.width && now.height === last.height;
        last = now;
        if (!moved)
            return;
        // (Its dialogs, modal or not -- Wayland only tells KWin a dialog is
        // modal from Qt 6.8 -- but not its menus.)
        for (const dialog of workspace.windowList()) {
            if (dialog.transientFor !== window || dialog.popupWindow)
                continue;
            const g = dialog.frameGeometry;
            dialog.frameGeometry = {x: g.x + dx, y: g.y + dy, width: g.width, height: g.height};
        }
    });
}

workspace.windowList().forEach(follow);
workspace.windowAdded.connect(follow);
