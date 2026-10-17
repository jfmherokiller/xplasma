    // XPlasma: XP's desktop menu ends with Properties -- XPlasma Properties.
    // Started independently of the executable engine: applying a look
    // restarts the shell, which destroys the engine's foreground process.
    P5Support.DataSource {
        id: xpLauncher
        engine: "executable"
        onNewData: (source, data) => disconnectSource(source)
    }
    PlasmaCore.Action {
        id: xpPropertiesAction
        text: "XPlasma Properties"
        icon.name: "preferences-desktop-theme"
        onTriggered: xpLauncher.connectSource(@LAUNCH@)
    }
