// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/package.h"

#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMutexLocker>

namespace xpl {

QByteArray encodePng(const QImage &image)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.convertToFormat(QImage::Format_ARGB32).save(&buffer, "PNG");
    return bytes;
}

namespace {
QByteArray escaped(const QString &text)
{
    return text.toHtmlEscaped().toUtf8();
}
} // namespace

void SvgSheet::image(const QString &id, const QImage &image)
{
    if (image.isNull() || image.width() <= 0 || image.height() <= 0)
        return;
    this->image(id, image.size(), encodePng(image));
}

void SvgSheet::image(const QString &id, QSize size, const QByteArray &png)
{
    if (size.width() <= 0 || size.height() <= 0)
        return;
    m_elements << QByteArray("<image id=\"") + escaped(id) + "\" x=\"" + QByteArray::number(m_width)
                      + "\" y=\"0\" width=\"" + QByteArray::number(size.width()) + "\" height=\""
                      + QByteArray::number(size.height())
                      + "\" preserveAspectRatio=\"none\" image-rendering=\"optimizeSpeed\" xlink:href=\"data:image/png;base64,"
                      + png.toBase64() + "\"/>";
    m_width += size.width();
    m_height = qMax(m_height, size.height());
}

void SvgSheet::hint(const QString &id, QSize size)
{
    m_elements << QByteArray("<rect id=\"") + escaped(id) + "\" x=\"" + QByteArray::number(m_width) + "\" y=\"0\" width=\""
                      + QByteArray::number(size.width()) + "\" height=\"" + QByteArray::number(size.height())
                      + "\" fill=\"none\"/>";
    m_width += size.width();
    m_height = qMax(m_height, size.height());
}

QByteArray SvgSheet::document() const
{
    QByteArray svg = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                     "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" width=\""
                     + QByteArray::number(qMax(1, m_width)) + "\" height=\"" + QByteArray::number(qMax(1, m_height)) + "\">\n";
    for (const QByteArray &e : m_elements)
        svg += "  " + e + "\n";
    return svg + "</svg>\n";
}

Package::Package(const QString &directory)
    : m_directory(QDir(directory).absolutePath())
{
    QDir(m_directory).removeRecursively();
    if (!QDir().mkpath(m_directory))
        m_error = QStringLiteral("can't create %1").arg(m_directory);
}

// (Plainly: a package is written whole into a folder emptied for it, and
// installed from there as a whole (apply's install). QSaveFile would sync
// every file to disk -- thousands, for the icon theme: most of the time a
// look took to generate.) Safe from several threads at once.
bool Package::write(const QString &relative, const QByteArray &bytes)
{
    const QString path = m_directory + QLatin1Char('/') + relative;
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(bytes) != bytes.size() || !file.flush()) {
        const QMutexLocker lock(&m_errorLock);
        if (m_error.isEmpty())
            m_error = QStringLiteral("%1: %2").arg(path, file.errorString());
        return false;
    }
    return true;
}

bool Package::write(const QString &relative, const QImage &image)
{
    return write(relative, encodePng(image));
}

bool Package::writeJson(const QString &relative, const QJsonObject &json)
{
    return write(relative, QJsonDocument(json).toJson(QJsonDocument::Indented));
}

QJsonObject pluginMetadata(const QString &id, const QString &name, const QString &description)
{
    return QJsonObject{
        {QStringLiteral("KPlugin"), QJsonObject{{QStringLiteral("Id"), id},
                                                {QStringLiteral("Name"), name},
                                                {QStringLiteral("Description"), description},
                                                {QStringLiteral("Authors"), QJsonArray{QJsonObject{{QStringLiteral("Name"), QStringLiteral("XPlasma")}}}},
                                                {QStringLiteral("Version"), QStringLiteral("1.0")},
                                                {QStringLiteral("License"), QStringLiteral("Unknown")}}},
        {QLatin1String(kGeneratedKey), true},
    };
}

} // namespace xpl
