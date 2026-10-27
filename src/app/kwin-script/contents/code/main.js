// SPDX-License-Identifier: GPL-3.0-or-later
// XPlasma's windows (XPlasma Properties, Date and Time Properties, ...) take
// their modal dialogs with them when they move -- the apply progress, Save
// As... A window can't move another on Wayland; KWin can. Only XPlasma's:
// every other application's windows are left as they are.

function ours(window) {
    return (window.desktopFileName || "").startsWith("fyi.hotsocket.xplasma");
}

// (Dialogs too: Properties is itself "transient" on X11 -- Qt makes a
// parentless dialog transient for its group -- and a dialog's own dialogs
// follow it. Each moves only its direct children, so nothing moves twice.)
function follow(window) {
    if (!ours(window))
        return;
    // (Copied: a read of frameGeometry can be a live reference to it --
    // Plasma 6.3's is -- and "last" would always equal "now".)
    const rect = g => ({x: g.x, y: g.y, width: g.width, height: g.height});
    let last = rect(window.frameGeometry);
    window.frameGeometryChanged.connect(() => {
        const now = rect(window.frameGeometry);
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
