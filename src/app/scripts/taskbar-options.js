// SPDX-License-Identifier: GPL-3.0-or-later
// The Taskbar and Start Menu options onto the running taskbar's widgets:
// grouping, the tray's hidden entries, the Start menu's search box.
// Idempotent; written by every apply and by Properties' Apply.
var GROUP = ${GROUP};
var HIDDEN = ${HIDDEN};
var SEARCH = ${SEARCH};
var START = ${START};
var BALLOONS = ${BALLOONS};
var log = [];
panels().forEach(function (p) {
    p.widgets().forEach(function (w) {
        w.currentConfigGroup = ['General'];
        if (w.type === 'org.kde.plasma.taskmanager') {
            // 1: by program; only once the taskbar is full, as XP grouped.
            w.writeConfig('groupingStrategy', GROUP ? 1 : 0);
            w.writeConfig('onlyGroupWhenFull', true);
            log.push('task buttons ' + (GROUP ? 'grouped when full' : 'never grouped'));
        } else if (w.type === 'org.kde.plasma.systemtray') {
            w.writeConfig('hiddenItems', HIDDEN);
            w.writeConfig('showAllItems', false);
            // Plasma's popups: their history (the notifications widget) always
            // in view, not behind the arrow while nothing is unread.
            var shown = w.readConfig('shownItems', []);
            shown = (typeof shown === 'string') ? (shown.length ? shown.split(',') : []) : shown;
            shown = shown.filter(function (id) { return id !== 'org.kde.plasma.notifications'; });
            if (!BALLOONS)
                shown.push('org.kde.plasma.notifications');
            w.writeConfig('shownItems', shown);
            log.push(HIDDEN.length + ' tray entries hidden');
        } else if (w.type === START) {
            w.writeConfig('searchBox', SEARCH);
            log.push('Start menu search ' + (SEARCH ? 'on' : 'off'));
        }
    });
});
print(log.join('\n'));
