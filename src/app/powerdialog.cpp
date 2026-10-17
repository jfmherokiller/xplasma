// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/powerdialog.h"
#include "app/media.h"
#include "core/dib.h"
#include "core/pe.h"
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QUrl>

namespace xpl {
QJsonObject writePowerDialog(const Look &look, const QString &directory, QString *error)
{
    const auto bytes = media::systemFile(QStringLiteral("msgina.dll"), error);
    if (!bytes) return {};
    const auto pe = PeResources::parse(*bytes, error);
    if (!pe) return {};
    QDir dir(directory);
    QDir().mkpath(directory);
    QJsonObject art;
    auto save = [&](const QString &name, const QImage &image) {
        const QString path = dir.filePath(QStringLiteral("power-%1.png").arg(name));
        if (image.isNull() || !image.save(path)) {
            if (error) *error = QStringLiteral("can't write power dialog image %1").arg(path);
            return false;
        }
        art.insert(name, QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()).toString());
        return true;
    };
    auto bitmap = [&](int id, QSize size) {
        const Resource *resource = pe->find(u"2", QString::number(id));
        QImage image = resource ? decodeDib(resource->data).image.convertToFormat(QImage::Format_ARGB32) : QImage();
        if (image.size() != size) {
            if (error) *error = QStringLiteral("msgina.dll bitmap %1 has an unexpected size").arg(id);
            return QImage();
        }
        // msgina uses magenta as the colour key for its flag and buttons.
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if ((image.pixel(x, y) & 0xffffff) == 0xff00ff) image.setPixel(x, y, 0);
        return image;
    };
    // High-colour artwork; 20140/20141 are the low-colour counterparts.
    const QImage background = bitmap(20142, QSize(313, 198));
    const QImage flag = bitmap(20143, QSize(48, 40));
    const QImage strip = bitmap(20150, QSize(32, 320));
    if (background.isNull() || flag.isNull() || strip.isNull()) return {};
    if (!save(QStringLiteral("background"), background) || !save(QStringLiteral("flag"), flag)) return {};
    const QStringList names{QStringLiteral("off"), QStringLiteral("sleep"), QStringLiteral("restart")};
    const QStringList states{QStringLiteral("normal"), QStringLiteral("pressed"), QStringLiteral("hot"), QStringLiteral("disabled")};
    const int starts[] = {0, 3, 6};
    for (int button = 0; button < 3; ++button)
        for (int state = 0; state < 4; ++state)
            if (!save(names[button] + QLatin1Char('-') + states[state], strip.copy(0, 32 * (state == 3 ? 9 : starts[button] + state), 32, 32))) return {};
    for (int state = 0; state < 3; ++state) {
        QImage button;
        if (look.renderer) {
            const int themeState[] = {1, 3, 2};
            button = look.renderer->background({QStringLiteral("button"), 1, themeState[state], {}}, QSize(60, 20));
        } else {
            button = QImage(60, 20, QImage::Format_ARGB32_Premultiplied);
            const QPalette palette = look.system.palette();
            button.fill(palette.color(QPalette::Button));
            QPainter painter(&button);
            if (state == 1) classic::sunkenEdge(&painter, button.rect(), palette);
            else classic::raisedEdge(&painter, button.rect(), palette);
        }
        if (!save(QStringLiteral("cancel-") + states[state], button)) return {};
    }
    art.insert(QStringLiteral("cancelText"), look.system.palette().color(QPalette::ButtonText).name());
    return art;
}
}
