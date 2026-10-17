// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.plasma.private.sessions as Sessions

Item {
    property var session: nativeSession
    Sessions.SessionManagement { id: nativeSession }
    // The helper has exited and released desktop input before dispatch.
    // Capability checks are repeated here in case they changed while open.
    function perform(action) {
        if (action === "suspend" && session.canSuspend) session.suspend();
        else if (action === "hibernate" && session.canHibernate) session.hibernate();
        else if (action === "shutdown" && session.canShutdown)
            session.requestShutdown(Sessions.SessionManagement.ConfirmationMode.Skip);
        else if (action === "reboot" && session.canReboot)
            session.requestReboot(Sessions.SessionManagement.ConfirmationMode.Skip);
    }
}
