// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Effects

// Pure presentation shared by the Plasma launcher and the isolated preview.
FocusScope {
    id: menu
    required property var themeData
    property string userName: "User"
    property url userPicture
    property var pinnedItems: []
    property var recentItems: []
    property var placeGroups: []
    property Component iconDelegate: null
    property bool canLogout: true
    property bool canShutdown: true
    property alias allProgramsItem: more
    property bool allProgramsOpen: false
    readonly property bool allProgramsHovered: moreMouse.containsMouse
    property Item recentFilesItem: null
    property bool recentFilesOpen: false
    readonly property bool recentFilesHovered: recentFilesItem ? recentFilesItem.hovered : false
    property int menuOpenDelay: 400
    // The search box (Taskbar and Start Menu options): its matches replace
    // the program list while there's text in it.
    property bool searchEnabled: false
    property var searchResults: []
    readonly property bool searching: searchEnabled && searchField.text.trim() !== ""
    readonly property real searchHeight: searchEnabled ? 34 : 0
    signal queryEdited(string text)
    function clearSearch() { searchField.text = ""; }
    signal requested(var action)
    // A right-click (or the Menu key) on an entry, at (x, y) in `item`.
    signal contextRequested(var action, Item item, real x, real y)
    // XP's drag and drop: a program drags out of the list as itself -- to
    // Quick Launch, the desktop, another place in the list -- and one dropped
    // on the list, from it or from All Programs, is pinned where it lands (a
    // pinned one moves there). Its favourite id.
    signal pinIdRequested(string id, int at)
    readonly property string favoriteMime: "application/x-xplasma-favorite"
    property Item dragEntry: null   // being dragged (dimmed meanwhile)
    readonly property bool dragging: dragEntry !== null
    property int dropSlot: -1       // before which pinned item it would land; -1: nowhere
    function slotFor(id, y) {       // y in the program list
        const n = pinnedItems.length;
        // A recent program dropped among the recent ones stays where it is.
        if (!pinnedItems.some(p => p.identity === id) && y > n * provisional.pinnedRowHeight + separatorHeight / 2)
            return -1;
        return Math.max(0, Math.min(n, Math.round(y / provisional.pinnedRowHeight)));
    }
    signal closeProgramsRequested()
    readonly property var parts: themeData.parts
    readonly property var metrics: themeData.layout
    readonly property var provisional: themeData.provisional
    readonly property var xpColors: themeData.palette
    // A frame round everything (Windows Classic's raised edge), when the look
    // has one: its content margins inset the rest.
    readonly property var frameInset: parts.frame ? parts.frame.content : [0, 0, 0, 0]

    // XP's height: the menu is as tall as its taller column needs (never
    // shorter than it was measured at), and when that won't fit the screen
    // above the taskbar, recent programs go from the bottom of the list
    // until it does.
    property real maximumHeight: 100000
    readonly property real chromeHeight: metrics.headerHeight + metrics.footerHeight + frameInset[2] + frameInset[3]
    readonly property real separatorHeight: parts.proglistseparator.height + provisional.separatorGap
    readonly property real programsFixed: parts.proglist.content[2] + parts.proglist.content[3] + metrics.moreHeight + searchHeight
        + pinnedItems.length * provisional.pinnedRowHeight
    readonly property int recentShown: {
        const room = maximumHeight - chromeHeight - programsFixed - (pinnedItems.length > 0 ? separatorHeight : 0);
        return Math.max(0, Math.min(recentItems.length, Math.floor(room / provisional.recentRowHeight)));
    }
    readonly property var shownRecent: recentItems.slice(0, recentShown)
    readonly property real programsNeeded: programsFixed + recentShown * provisional.recentRowHeight
        + (pinnedItems.length > 0 && recentShown > 0 ? separatorHeight : 0)
    readonly property real placesNeeded: placesColumn.height + parts.placeslist.content[2] + parts.placeslist.content[3]
    readonly property int bodyHeight: Math.ceil(Math.max(metrics.height - chromeHeight,
        Math.min(maximumHeight - chromeHeight, Math.max(programsNeeded, placesNeeded))))
    width: metrics.width
    height: chromeHeight + bodyHeight
    focus: true
    Keys.onEscapePressed: {
        if (allProgramsOpen || recentFilesOpen) closeProgramsRequested();
        else if (searchField.text !== "") clearSearch();
        else requested("close");
    }
    // Type to search: printable keys anywhere in the menu go to the box.
    Keys.onPressed: event => {
        if (!searchEnabled || searchField.activeFocus || event.text.length !== 1
            || event.text.charCodeAt(0) < 32 || (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)))
            return;
        searchField.text += event.text;
        searchField.cursorPosition = searchField.text.length;
        searchField.forceActiveFocus();
        event.accepted = true;
    }
    function resetScroll() { programScroll.contentY = 0; }
    onAllProgramsOpenChanged: if (!allProgramsOpen) closeProgramsTimer.stop()
    Timer {
        id: closeProgramsTimer
        interval: menu.menuOpenDelay
        onTriggered: if (menu.allProgramsOpen) menu.closeProgramsRequested()
    }

    component Art: BorderImage {
        required property var spec
        source: spec.url
        border.left: spec.sizing[0]
        border.right: spec.sizing[1]
        border.top: spec.sizing[2]
        border.bottom: spec.sizing[3]
        horizontalTileMode: BorderImage.Stretch
        verticalTileMode: BorderImage.Stretch
        smooth: false
    }

    component Label: Text {
        font.family: menu.themeData.font.family
        font.pixelSize: menu.themeData.font.pixels
        renderType: Text.NativeRendering
        elide: Text.ElideRight
    }

    component Entry: Item {
        id: entry
        required property var entryData
        property int iconSize: 24
        property color textColor: menu.xpColors.programText
        property bool bold: false
        property int pinnedIndex: -1       // its place among the pinned, if it's one
        property bool draggable: false
        // A long name runs onto a second line rather than being cut short,
        // as XP's places do after its Explorer update (XP Live's "Moje
        // bieżące dokumenty"), where there's no description under it. The
        // row grows by what the second line adds. (Not yet in the program
        // list: its height and drop slots count fixed rows.)
        property bool wrapping: false
        readonly property bool wraps: wrapping && !(entryData.description)
        readonly property real extraHeight: title.lineCount > 1 ? title.height - title.height / title.lineCount : 0
        opacity: menu.dragEntry === entry ? 0.5 : 1
        readonly property bool hovered: hover.containsMouse
        readonly property bool isRecentFiles: entryData.action === "recent-documents"
        readonly property bool highlighted: hovered || activeFocus || (isRecentFiles && menu.recentFilesOpen)
        Component.onCompleted: if (isRecentFiles) menu.recentFilesItem = entry
        Component.onDestruction: if (menu.recentFilesItem === entry) menu.recentFilesItem = null
        signal activated()
        function activate() {
            recentOpenTimer.stop();
            if (isRecentFiles && menu.recentFilesOpen) menu.closeProgramsRequested();
            else activated();
        }
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: entryData.label
        Accessible.onPressAction: activate()
        Keys.onReturnPressed: activate()
        Keys.onSpacePressed: activate()
        Keys.onMenuPressed: menu.contextRequested(entryData.action, entry, 0, entry.height)
        Keys.onDownPressed: nextItemInFocusChain().forceActiveFocus(Qt.TabFocusReason)
        Keys.onUpPressed: nextItemInFocusChain(false).forceActiveFocus(Qt.BacktabFocusReason)
        Rectangle {
            anchors.fill: parent
            visible: entry.highlighted
            color: menu.xpColors.highlight
        }
        Loader {
            id: icon
            x: 2
            anchors.verticalCenter: parent.verticalCenter
            width: entry.iconSize
            height: width
            property var iconSource: entry.entryData.icon || ""
            sourceComponent: menu.iconDelegate || bitmapIcon
            Component {
                id: bitmapIcon
                Image {
                    source: parent.iconSource
                    fillMode: Image.PreserveAspectFit
                    smooth: false
                }
            }
        }
        // A place keeps room at its right for the arrow of one that opens a
        // menu (My Recent Documents), whether it has one or not: its words
        // get only what's between icon and arrow -- none in Mac Lion's 50px
        // column, which shows icons alone on XP (measured: the arrow 6px in
        // from the content's right edge, 4px wide).
        property bool arrowSlot: false
        readonly property int arrowRoom: arrowSlot ? 13 : 4
        Text {
            id: arrow
            visible: entry.isRecentFiles
            anchors.right: parent.right
            anchors.rightMargin: 4
            anchors.verticalCenter: parent.verticalCenter
            // (Marlett's menu arrow, from XP's own fonts, in the words' colour.)
            font.family: "Marlett"
            font.pixelSize: menu.themeData.font.pixels
            text: "8"
            renderType: Text.NativeRendering
            color: entry.highlighted ? menu.xpColors.highlightText : entry.textColor
        }
        Column {
            x: icon.x + icon.width + 6
            width: Math.max(0, parent.width - x - entry.arrowRoom)
            visible: width > 0
            anchors.verticalCenter: parent.verticalCenter
            Label {
                id: title
                width: parent.width
                text: entry.entryData.label
                wrapMode: entry.wraps ? Text.Wrap : Text.NoWrap
                maximumLineCount: entry.wraps ? 2 : 1
                font.bold: entry.bold
                color: entry.highlighted ? menu.xpColors.highlightText : entry.textColor
            }
            Label {
                width: parent.width
                visible: text.length > 0
                text: entry.entryData.description || ""
                color: entry.highlighted ? menu.xpColors.highlightText : menu.xpColors.secondaryText
            }
        }
        MouseArea {
            id: hover
            anchors.fill: parent
            hoverEnabled: true
            onEntered: {
                if (entry.isRecentFiles && !menu.recentFilesOpen) recentOpenTimer.restart();
                else if (menu.allProgramsOpen) closeProgramsTimer.restart();
            }
            onExited: { closeProgramsTimer.stop(); recentOpenTimer.stop(); }
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            // Dragging, past the system's drag distance: the list's, not a flick.
            preventStealing: entry.draggable
            drag.target: entry.draggable ? dragProxy : null
            onPressed: {
                // (What the drag shows: the entry's icon.)
                if (entry.draggable)
                    icon.grabToImage(result => dragProxy.Drag.imageSource = result.url);
            }
            onReleased: { dragProxy.x = 0; dragProxy.y = 0; }
            onClicked: mouse => {
                if (mouse.button === Qt.RightButton)
                    menu.contextRequested(entry.entryData.action, entry, mouse.x, mouse.y);
                else
                    entry.activate();
            }
        }
        Item {
            // What a drag carries: the program (for this list), and its
            // launcher (for Quick Launch, the desktop, a file manager).
            id: dragProxy
            width: entry.iconSize
            height: width
            Drag.dragType: Drag.Automatic
            Drag.supportedActions: Qt.CopyAction | Qt.LinkAction
            Drag.hotSpot.x: width / 2
            Drag.hotSpot.y: height / 2
            Drag.mimeData: {
                let data = {};
                data[menu.favoriteMime] = entry.entryData.favoriteId || "";
                if (entry.entryData.url) data["text/uri-list"] = entry.entryData.url;
                return data;
            }
            Drag.active: hover.drag.active && entry.draggable && !!entry.entryData.favoriteId
            Drag.onActiveChanged: menu.dragEntry = Drag.active ? entry : null
        }
        Timer {
            id: recentOpenTimer
            interval: menu.menuOpenDelay
            onTriggered: if (entry.hovered && menu.visible && !menu.recentFilesOpen) entry.activated()
        }
    }

    Loader {
        active: menu.parts.frame !== undefined
        anchors.fill: parent
        sourceComponent: Art { spec: menu.parts.frame }
    }

    Art {
        id: header
        objectName: "header"
        x: menu.frameInset[0]
        y: menu.frameInset[2]
        width: parent.width - menu.frameInset[0] - menu.frameInset[1]
        height: menu.metrics.headerHeight
        spec: menu.parts.userpane
        // XP's Start panel is a window shaped by its art: where the user
        // pane's art is transparent there's no window, and what's drawn
        // there doesn't show (measured, Aero Vista: no name at all, its
        // picture only where the art's glass frame is). So the pane's
        // contents are cut to its art. (Classic's pane is solid.)
        Art {
            id: headerMask
            anchors.fill: parent
            spec: menu.parts.userpane
            visible: false
            layer.enabled: true
        }
        Item {
            id: headerContent
            anchors.fill: parent
            layer.enabled: menu.provisional.userPictureX === undefined
            layer.effect: MultiEffect {
                maskEnabled: true
                maskSource: headerMask
            }
            // The picture as XP places it (measured, docs/start-menu-avatar.md):
            // a 48x48 box with UserPicture's frame round it, its ContentMargins
            // wide (Luna's 8, 6, 8, 6: a 62x62 frame), as far in from the pane's
            // left as from its top -- centred in the pane's height. Fan styles'
            // margins move the picture with it: XP Live's 258 / 20 put it in
            // the glass on the right. The account picture is fitted in the box,
            // not cropped. (Classic's Start menu keeps its own measured place.)
            Item {
                id: pictureFrame
                readonly property var margins: menu.parts.userpicture.content
                readonly property bool measured: menu.provisional.userPictureX === undefined
                readonly property int frameWidth: 48 + margins[0] + margins[1]
                readonly property int frameHeight: 48 + margins[2] + margins[3]
                readonly property int inset: Math.trunc((header.height - frameHeight) / 2)
                x: measured ? inset : menu.provisional.userPictureX
                y: measured ? inset : menu.provisional.userPictureY
                width: measured ? frameWidth : menu.parts.userpicture.width
                height: measured ? frameHeight : menu.parts.userpicture.height
                // (Drawn at its size by the app, as uxtheme draws it; not where
                // it would only be the picture's own box.)
                Image {
                    anchors.fill: parent
                    visible: pictureFrame.measured && menu.parts.userpicture.frame !== undefined
                             && !(pictureFrame.frameWidth === 48 && pictureFrame.frameHeight === 48)
                    source: visible ? menu.parts.userpicture.frame : ""
                    smooth: false
                }
                Art {
                    anchors.fill: parent
                    spec: menu.parts.userpicture
                    visible: !pictureFrame.measured
                }
                Image {
                    id: picture
                    x: pictureFrame.margins[0]
                    y: pictureFrame.margins[2]
                    width: pictureFrame.measured ? 48 : parent.width - x - pictureFrame.margins[1]
                    height: pictureFrame.measured ? 48 : parent.height - y - pictureFrame.margins[3]
                    source: menu.userPicture
                    fillMode: pictureFrame.measured ? Image.PreserveAspectFit : Image.PreserveAspectCrop
                    smooth: false
                    // XP's picture opens User Accounts to pick another; KDE's
                    // Users page is where that is now.
                    Accessible.role: Accessible.Button
                    Accessible.name: "Change your picture"
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: menu.requested({kcm: "kcm_users"})
                    }
                }
            }
            // The name's shadow as the style says: a hard copy ("single"), the
            // copy softened ("continuous" -- uxtheme's, as the Start button's
            // label has it: a box blur of a pixel, twice), or none.
            Label {
                id: userShadow
                readonly property string type: menu.themeData.userShadowType ?? "single"
                visible: type === "single" || type === "continuous"
                x: userLabel.x + menu.themeData.userShadowOffset[0]
                y: userLabel.y + menu.themeData.userShadowOffset[1]
                width: userLabel.width
                text: userLabel.text
                font: userLabel.font
                color: menu.xpColors.userShadow
                layer.enabled: type === "continuous"
                layer.effect: MultiEffect {
                    blurEnabled: true
                    blur: 1.0
                    blurMax: 2
                }
            }
            Label {
                id: userLabel
                // (XP: two SM_CYEDGEs past the frame.)
                x: pictureFrame.x + pictureFrame.width + (pictureFrame.measured ? 4 : menu.provisional.userNameGap)
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - x - 10
                text: menu.userName
                font.family: menu.themeData.userFont.family
                font.pixelSize: menu.themeData.userFont.pixels
                font.bold: menu.themeData.userFont.bold
                font.italic: menu.themeData.userFont.italic
                color: menu.xpColors.userText
            }
        }
    }

    Art {
        id: programs
        objectName: "programs"
        x: menu.frameInset[0]
        y: header.y + header.height
        width: menu.metrics.leftWidth
        height: menu.bodyHeight - menu.metrics.moreHeight - menu.searchHeight
        spec: menu.parts.proglist
        Flickable {
            id: programScroll
            objectName: "programScroll"
            anchors.fill: parent
            anchors.leftMargin: programs.spec.content[0]
            anchors.rightMargin: programs.spec.content[1]
            anchors.topMargin: programs.spec.content[2]
            anchors.bottomMargin: programs.spec.content[3]
            clip: true
            contentWidth: width
            contentHeight: programEntries.height
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.StopAtBounds
            function reveal(item) {
                const y = item.mapToItem(programEntries, 0, 0).y;
                if (y < contentY) contentY = y;
                else if (y + item.height > contentY + height)
                    contentY = Math.max(0, Math.min(contentHeight - height, y + item.height - height));
            }
            Column {
                id: programEntries
                objectName: "programEntries"
                width: parent.width
                Repeater {
                    model: menu.searching ? [] : menu.pinnedItems
                    delegate: Entry {
                        required property var modelData
                        required property int index
                        pinnedIndex: index
                        draggable: true
                        width: programEntries.width
                        height: menu.provisional.pinnedRowHeight
                        iconSize: 32
                        bold: true
                        entryData: modelData
                        onActivated: menu.requested(modelData.action)
                        onActiveFocusChanged: if (activeFocus) programScroll.reveal(this)
                    }
                }
                Item {
                    width: parent.width
                    visible: !menu.searching && menu.pinnedItems.length > 0 && menu.recentShown > 0
                    height: visible ? menu.parts.proglistseparator.height + menu.provisional.separatorGap : 0
                    Image {
                        objectName: "pinnedSeparator"
                        // Center in the column, not its asymmetric content inset.
                        x: (programs.width - width) / 2 - programs.spec.content[0]
                        anchors.verticalCenter: parent.verticalCenter
                        source: menu.parts.proglistseparator.url
                        smooth: false
                    }
                }
                Repeater {
                    model: menu.searching ? [] : menu.shownRecent
                    delegate: Entry {
                        required property var modelData
                        draggable: true
                        width: programEntries.width
                        height: menu.provisional.recentRowHeight
                        iconSize: 32
                        entryData: modelData
                        onActivated: menu.requested(modelData.action)
                        onActiveFocusChanged: if (activeFocus) programScroll.reveal(this)
                    }
                }
                Repeater {
                    id: searchRepeater
                    objectName: "searchResults"
                    model: menu.searching ? menu.searchResults : []
                    delegate: Entry {
                        required property var modelData
                        width: programEntries.width
                        height: menu.provisional.recentRowHeight
                        iconSize: 32
                        entryData: modelData
                        onActivated: menu.requested(modelData.action)
                        onActiveFocusChanged: if (activeFocus) programScroll.reveal(this)
                        Keys.onUpPressed: event => {
                            const previous = nextItemInFocusChain(false);
                            if (previous === searchField || previous === more) searchField.forceActiveFocus();
                            else previous.forceActiveFocus(Qt.BacktabFocusReason);
                        }
                    }
                }
                Label {
                    objectName: "noResults"
                    visible: menu.searching && menu.searchResults.length === 0
                    width: programEntries.width
                    leftPadding: 8; topPadding: 8
                    elide: Text.ElideNone
                    wrapMode: Text.Wrap
                    text: "No items match your search."
                    color: menu.xpColors.programText
                }
            }
        }
        DropArea {
            // Programs dropped on the list: pinned where they land.
            objectName: "pinDropArea"
            anchors.fill: programScroll
            keys: [menu.favoriteMime]
            onPositionChanged: drag => menu.dropSlot = menu.slotFor(drag.getDataAsString(menu.favoriteMime), drag.y + programScroll.contentY)
            onExited: menu.dropSlot = -1
            onDropped: drop => {
                const id = drop.getDataAsString(menu.favoriteMime);
                const slot = id ? menu.slotFor(id, drop.y + programScroll.contentY) : -1;
                menu.dropSlot = -1;
                if (slot < 0) return;
                drop.accept(Qt.CopyAction);
                menu.pinIdRequested(id, slot);
            }
        }
        Rectangle {
            // Where a dragged program would land: XP's insertion mark.
            objectName: "dropMark"
            visible: menu.dropSlot >= 0
            parent: programEntries.parent
            x: 4
            y: menu.dropSlot * menu.provisional.pinnedRowHeight - 1
            width: programEntries.width - 8
            height: 2
            color: menu.xpColors.programText
        }
        Rectangle {
            // Only appears when favorites/recent apps exceed the fixed pane.
            visible: programScroll.contentHeight > programScroll.height
            width: 2
            x: parent.width - programs.spec.content[1] - width
            height: Math.max(12, programScroll.height * programScroll.height / Math.max(1, programScroll.contentHeight))
            y: programScroll.y + (programScroll.height - height) * programScroll.contentY
                / Math.max(1, programScroll.contentHeight - programScroll.height)
            color: menu.xpColors.programText
            opacity: 0.35
        }
    }

    Art {
        id: more
        objectName: "allPrograms"
        x: programs.x
        y: programs.y + programs.height
        width: programs.width
        height: menu.metrics.moreHeight
        spec: menu.parts.moreprograms
        readonly property bool highlighted: moreMouse.containsMouse || more.activeFocus || menu.allProgramsOpen
        activeFocusOnTab: true
        Accessible.role: Accessible.ButtonMenu
        Accessible.name: "All Programs"
        function open() {
            openTimer.stop();
            if (menu.allProgramsOpen) menu.closeProgramsRequested();
            else menu.requested("all-programs");
        }
        Accessible.onPressAction: open()
        Keys.onReturnPressed: open()
        Keys.onSpacePressed: open()
        Image {
            objectName: "allProgramsSeparator"
            y: menu.provisional.moreTopGap
            anchors.horizontalCenter: parent.horizontalCenter
            source: menu.parts.proglistseparator.url
            smooth: false
        }
        Rectangle {
            objectName: "allProgramsHighlight"
            x: more.spec.content[0]
            y: menu.provisional.moreTopGap + menu.parts.proglistseparator.height
            width: parent.width - x - more.spec.content[1]
            height: parent.height - y - more.spec.content[3]
            color: menu.xpColors.highlight
            visible: more.highlighted
        }
        Row {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: (menu.provisional.moreTopGap - menu.provisional.moreBottomExtra) / 2
            spacing: 8
            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: "All Programs"
                color: more.highlighted ? menu.xpColors.highlightText : menu.xpColors.programText
                font.family: menu.themeData.moreFont.family
                font.pixelSize: menu.themeData.moreFont.pixels
                font.bold: menu.themeData.moreFont.bold
            }
            Image {
                source: (more.highlighted && menu.parts["moreprogramsarrow-hot"]
                         ? menu.parts["moreprogramsarrow-hot"] : menu.parts.moreprogramsarrow).url
                smooth: false
            }
        }
        MouseArea {
            id: moreMouse
            anchors.fill: parent
            hoverEnabled: true
            onEntered: if (!menu.allProgramsOpen) openTimer.restart()
            onExited: openTimer.stop()
            onClicked: more.open()
        }
        Timer {
            id: openTimer
            interval: menu.menuOpenDelay
            onTriggered: if (moreMouse.containsMouse && menu.visible && !menu.allProgramsOpen)
                menu.requested("all-programs")
        }
    }

    Art {
        id: search
        objectName: "searchBox"
        visible: menu.searchEnabled
        x: programs.x
        y: more.y + more.height
        width: programs.width
        height: menu.searchHeight
        // (The All Programs strip's art: the column's own fill, in any look.)
        spec: menu.parts.moreprograms
        Rectangle {
            id: searchFrame
            anchors.fill: parent
            anchors.leftMargin: 6; anchors.rightMargin: 8
            anchors.topMargin: 4; anchors.bottomMargin: 6
            color: "white"
            border.width: 1
            border.color: searchField.activeFocus ? menu.xpColors.highlight : "#7f9db9"   // XP's edit border
            TextInput {
                id: searchField
                objectName: "searchField"
                anchors.fill: parent
                anchors.leftMargin: 4; anchors.rightMargin: 4
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                color: "black"
                selectByMouse: true
                font.family: menu.themeData.moreFont.family
                font.pixelSize: menu.themeData.moreFont.pixels
                activeFocusOnTab: true
                Accessible.role: Accessible.EditableText
                Accessible.name: "Search programs"
                onTextChanged: menu.queryEdited(text)
                Keys.onDownPressed: if (searchRepeater.count > 0) searchRepeater.itemAt(0).forceActiveFocus(Qt.TabFocusReason)
                Keys.onReturnPressed: if (menu.searchResults.length > 0) menu.requested(menu.searchResults[0].action)
                Keys.onEnterPressed: if (menu.searchResults.length > 0) menu.requested(menu.searchResults[0].action)
                Keys.onEscapePressed: event => {
                    if (text !== "") { text = ""; event.accepted = true; }
                    else event.accepted = false;
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: searchField.text === ""   // (Vista's: until typing starts)
                    text: "Search programs"
                    color: "#808080"
                    font: searchField.font
                }
            }
        }
    }

    Art {
        id: places
        objectName: "places"
        x: programs.x + programs.width
        y: header.y + header.height
        width: parent.width - x - menu.frameInset[1]
        height: menu.bodyHeight
        spec: menu.parts.placeslist
        // Each pane is a window of its own on XP, so what a negative
        // ContentMargin pushes past it is cut off: Aero Vista's -29 (an
        // icon and its gap) hides the places' icons, as Vista has none.
        clip: true
        Column {
            id: placesColumn
            x: places.spec.content[0]
            y: places.spec.content[2]
            width: parent.width - x - places.spec.content[1]
            Repeater {
                model: menu.placeGroups
                delegate: Column {
                    id: group
                    required property var modelData
                    required property int index
                    width: placesColumn.width
                    Repeater {
                        model: group.modelData
                        delegate: Entry {
                            required property var modelData
                            width: group.width
                            wrapping: true
                            arrowSlot: true
                            height: menu.provisional.placesRowHeight + extraHeight
                            textColor: menu.xpColors.placesText
                            bold: group.index === 0
                            entryData: modelData
                            onActivated: menu.requested(modelData.action)
                        }
                    }
                    Item {
                        width: parent.width
                        height: visible ? menu.parts.placeslistseparator.height + menu.provisional.separatorGap : 0
                        visible: group.index < menu.placeGroups.length - 1
                        // An item of the list: centred in its content area
                        // and cut at it, as XP Live's shows on XP (its 162px
                        // line seen from the pane's edge to 120, where the
                        // content area ends).
                        clip: true
                        Image {
                            x: (parent.width - width) / 2
                            anchors.verticalCenter: parent.verticalCenter
                            source: menu.parts.placeslistseparator.url
                            smooth: false
                        }
                    }
                }
            }
        }
    }

    Art {
        id: footer
        objectName: "footer"
        x: menu.frameInset[0]
        y: parent.height - height - menu.frameInset[3]
        width: parent.width - menu.frameInset[0] - menu.frameInset[1]
        height: menu.metrics.footerHeight
        spec: menu.parts.logoff
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 9
            anchors.verticalCenter: parent.verticalCenter
            spacing: 12
            Repeater {
                model: [{label: "Log Off", action: "logoff"}, {label: "Turn Off Computer", action: "shutdown"}]
                delegate: Item {
                    id: button
                    required property var modelData
                    enabled: modelData.action === "logoff" ? menu.canLogout : menu.canShutdown
                    opacity: enabled ? 1 : 0.5
                    activeFocusOnTab: enabled
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.label
                    Accessible.onPressAction: menu.requested(modelData.action)
                    Keys.onReturnPressed: menu.requested(modelData.action)
                    Keys.onSpacePressed: menu.requested(modelData.action)
                    width: buttonContent.width
                    height: 28
                    Row {
                        id: buttonContent
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 5
                        Image {
                            // (None where the style's strip has no pictures: its words alone.)
                            visible: status === Image.Ready
                            source: (buttonMouse.containsMouse && menu.parts["logoffbuttons-hot"]
                                     ? menu.parts["logoffbuttons-hot"] : menu.parts.logoffbuttons)[button.modelData.action] ?? ""
                            smooth: false
                        }
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            text: button.modelData.label
                            color: menu.xpColors.footerText
                        }
                    }
                    MouseArea {
                        id: buttonMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: menu.requested(button.modelData.action)
                    }
                }
            }
        }
    }
}
