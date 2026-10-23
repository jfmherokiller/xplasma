// SPDX-License-Identifier: GPL-3.0-or-later
// xplasma-power: the Start menu's Turn Off Computer chooser, on its own --
// a small program that starts quickly, not XPlasma Properties.
//
//   xplasma-power --power-dialog THEME_JSON [--power-capabilities ACTIONS]
//
// Prints the chosen action (suspend, hibernate, shutdown, reboot) after
// closing; the Start menu acts on it. KWin lets it capture the desktop
// through its own desktop entry (fyi.hotsocket.xplasma.power.desktop).
#include "app/editor/powerprompt.h"

#include <QApplication>
#include <QCommandLineParser>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("xplasma-power"));
    QApplication::setApplicationDisplayName(QStringLiteral("Turn off computer"));
    QApplication::setDesktopFileName(QStringLiteral("fyi.hotsocket.xplasma.power"));
    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption theme(QStringLiteral("power-dialog"), QStringLiteral("The Start menu's theme.json."), QStringLiteral("THEME_JSON"));
    const QCommandLineOption capabilities(QStringLiteral("power-capabilities"), QStringLiteral("Available power actions, comma separated."),
                                          QStringLiteral("ACTIONS"));
    parser.addOption(theme);
    parser.addOption(capabilities);
    parser.process(app);
    if (!parser.isSet(theme))
        parser.showHelp(2);
    return xpl::editor::runPowerPrompt(parser.value(theme), parser.value(capabilities).split(QLatin1Char(','), Qt::SkipEmptyParts));
}
