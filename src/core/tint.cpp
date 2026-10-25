// SPDX-License-Identifier: GPL-3.0-or-later
#include "tint.h"

#include <QStringList>

#include <algorithm>
#include <array>
#include <cmath>

namespace xpl {

namespace {

// sRGB <-> CIELAB (D65), by the book.
struct Lab
{
    double l, a, b;
};

const std::array<double, 256> &linearTable()
{
    static const std::array<double, 256> table = [] {
        std::array<double, 256> t{};
        for (int i = 0; i < 256; ++i) {
            const double c = i / 255.0;
            t[i] = c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
        }
        return t;
    }();
    return table;
}

constexpr double kXn = 0.95047, kYn = 1.0, kZn = 1.08883;
constexpr double kDelta = 6.0 / 29.0;

double labF(double t)
{
    return t > kDelta * kDelta * kDelta ? std::cbrt(t) : t / (3 * kDelta * kDelta) + 4.0 / 29.0;
}

double labFInverse(double t)
{
    return t > kDelta ? t * t * t : 3 * kDelta * kDelta * (t - 4.0 / 29.0);
}

Lab toLab(QRgb c)
{
    const auto &lin = linearTable();
    const double r = lin[qRed(c)], g = lin[qGreen(c)], b = lin[qBlue(c)];
    const double x = 0.4124564 * r + 0.3575761 * g + 0.1804375 * b;
    const double y = 0.2126729 * r + 0.7151522 * g + 0.0721750 * b;
    const double z = 0.0193339 * r + 0.1191920 * g + 0.9503041 * b;
    const double fx = labF(x / kXn), fy = labF(y / kYn), fz = labF(z / kZn);
    return {116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz)};
}

// Linear RGB for a Lab colour; any channel may be out of [0, 1].
std::array<double, 3> toLinear(const Lab &lab)
{
    const double fy = (lab.l + 16) / 116;
    const double x = kXn * labFInverse(fy + lab.a / 500);
    const double y = kYn * labFInverse(fy);
    const double z = kZn * labFInverse(fy - lab.b / 200);
    return {3.2404542 * x - 1.5371385 * y - 0.4985314 * z,
            -0.9692660 * x + 1.8760108 * y + 0.0415560 * z,
            0.0556434 * x - 0.2040259 * y + 1.0572252 * z};
}

bool inGamut(const std::array<double, 3> &rgb)
{
    constexpr double e = 1e-4;
    for (double c : rgb)
        if (c < -e || c > 1 + e)
            return false;
    return true;
}

int toByte(double linear)
{
    linear = std::clamp(linear, 0.0, 1.0);
    const double c = linear <= 0.0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1 / 2.4) - 0.055;
    return std::clamp(int(std::lround(c * 255)), 0, 255);
}

constexpr double kPi = 3.14159265358979323846;

} // namespace

bool Tint::isIdentity() const
{
    return hue == 0 && chroma == 1 && lightness == 0;
}

std::optional<Tint> Tint::parse(const QString &text)
{
    const QStringList parts = text.split(QLatin1Char(','));
    if (parts.size() != 3)
        return std::nullopt;
    bool ok[3] = {};
    Tint t;
    t.hue = parts[0].trimmed().toDouble(&ok[0]);
    t.chroma = parts[1].trimmed().toDouble(&ok[1]);
    t.lightness = parts[2].trimmed().toDouble(&ok[2]);
    if (!ok[0] || !ok[1] || !ok[2] || !std::isfinite(t.hue) || !std::isfinite(t.chroma) || !std::isfinite(t.lightness))
        return std::nullopt;
    t.hue = std::clamp(t.hue, -180.0, 180.0);
    t.chroma = std::clamp(t.chroma, 0.0, 2.0);
    t.lightness = std::clamp(t.lightness, -50.0, 50.0);
    return t;
}

QString Tint::toString() const
{
    return QStringLiteral("%1,%2,%3").arg(hue).arg(chroma).arg(lightness);
}

Tinter::Tinter(const Tint &tint)
    : m_tint(tint)
{
}

QRgb Tinter::apply(QRgb colour) const
{
    const QRgb rgb = colour | 0xff000000u;
    {
        QMutexLocker lock(&m_lock);
        if (auto it = m_memo.constFind(rgb); it != m_memo.cend())
            return (it.value() & 0x00ffffffu) | (colour & 0xff000000u);
    }
    const Lab lab = toLab(rgb);
    const double c = std::hypot(lab.a, lab.b);
    const double h = std::atan2(lab.b, lab.a) + m_tint.hue * kPi / 180;
    // Lightness moves with colourfulness: none for greys, all from C* 25 up.
    const double weight = std::clamp(c / 25.0, 0.0, 1.0);
    const double l = std::clamp(lab.l + m_tint.lightness * weight, 0.0, 100.0);
    double chroma = c * m_tint.chroma;
    auto at = [&](double cc) { return toLinear({l, cc * std::cos(h), cc * std::sin(h)}); };
    std::array<double, 3> out = at(chroma);
    if (!inGamut(out)) {
        double lo = 0, hi = chroma;
        for (int i = 0; i < 14; ++i) {
            const double mid = (lo + hi) / 2;
            (inGamut(at(mid)) ? lo : hi) = mid;
        }
        out = at(lo);
    }
    const QRgb result = qRgb(toByte(out[0]), toByte(out[1]), toByte(out[2]));
    {
        QMutexLocker lock(&m_lock);
        m_memo.insert(rgb, result);
    }
    return (result & 0x00ffffffu) | (colour & 0xff000000u);
}

void Tinter::apply(QImage &image, const QSet<QRgb> &keep) const
{
    if (image.isNull())
        return;
    if (image.format() != QImage::Format_ARGB32)
        image = image.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); ++y) {
        auto *row = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x)
            if (!keep.contains(row[x] & 0x00ffffffu))
                row[x] = apply(row[x]);
    }
}

} // namespace xpl
