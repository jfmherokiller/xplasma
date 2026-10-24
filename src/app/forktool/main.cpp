// SPDX-License-Identifier: GPL-3.0-or-later
// xplasma-forktool: what building XPlasma's forks of Plasma's widgets asks
// of XPlasma (cmake/forks.cmake builds it for this machine and runs it) --
// the fork catalogue and the patched sources, on Qt Core alone, so a change
// elsewhere in the app doesn't rebuild it.
//
//   xplasma-forktool fork-info SERIES
//       the series' Qt floor, sources and targets, one per line
//       ("qtfloor 6.10", "source PROJECT VERSION SHA256", "target PROJECT ID")
//   xplasma-forktool fork-sources SERIES PRISTINE WORK
//       the series' patched source in WORK, synced from the trees in PRISTINE
#include "app/forks.h"

#include <QCoreApplication>
#include <QTextStream>

using namespace xpl;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments().mid(1);
    QTextStream out(stdout), err(stderr);
    const QString command = args.value(0);
    QString error;
    if (command == QLatin1String("fork-info") && args.size() == 2) {
        const auto s = forks::series(args.at(1), &error);
        if (!s) {
            err << "xplasma-forktool: " << error << Qt::endl;
            return 1;
        }
        out << "qtfloor " << s->qtFloor << Qt::endl;
        for (const forks::Source &src : s->sources)
            out << "source " << src.project << ' ' << src.version << ' ' << src.sha256 << Qt::endl;
        for (const forks::Widget &w : s->widgets)
            out << "target " << w.project << ' ' << w.id << Qt::endl;
        return 0;
    }
    if (command == QLatin1String("fork-sources") && args.size() == 4) {
        const auto s = forks::series(args.at(1), &error);
        const auto written = s ? forks::syncSources(*s, args.at(2), args.at(3), &error) : std::nullopt;
        if (!written) {
            err << "xplasma-forktool: " << error << Qt::endl;
            return 1;
        }
        out << *written << " file(s) changed" << Qt::endl;
        return 0;
    }
    err << "usage: xplasma-forktool fork-info SERIES | fork-sources SERIES PRISTINE WORK" << Qt::endl;
    return 2;
}
