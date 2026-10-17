// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/editor/powerdesktop.h"
#include <QApplication>
#include <QCursor>
#include <QPainter>
#include <QPixmap>
#include <QScreen>
#include <QWidget>
#include <QWindow>

namespace xpl::editor {
QImage PowerDesktop::grayscale(const QImage &source)
{
    QImage image = source.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); ++y) {
        auto *pixels = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const int gray = qGray(pixels[x]);
            pixels[x] = qRgba(gray, gray, gray, qAlpha(pixels[x]));
        }
    }
    return image;
}
namespace {
class X11Desktop final : public PowerDesktop
{
public:
    ~X11Desktop() override { releaseInput(); }
    bool prepare(QWidget *overlay, QString *error) override
    {
        m_overlay = overlay;
        QRect desktop;
        const auto screens = QGuiApplication::screens();
        for (QScreen *screen : screens) desktop |= screen->geometry();
        if (desktop.isEmpty()) return false;
        m_backdrops.clear();
        for (QScreen *screen : screens) {
            const QPixmap capture = screen->grabWindow(0);
            if (capture.isNull()) {
                if (error) *error = QStringLiteral("could not capture screen %1").arg(screen->name());
                m_backdrops.clear(); return false;
            }
            m_backdrops.append({screen->geometry().translated(-desktop.topLeft()), capture,
                               QPixmap::fromImage(grayscale(capture.toImage()))});
            // Cancel before stale geometry can leave an uncovered monitor.
            QObject::connect(screen, &QScreen::geometryChanged, overlay, &QWidget::close);
        }
        QObject::connect(qApp, &QGuiApplication::screenAdded, overlay, &QWidget::close);
        QObject::connect(qApp, &QGuiApplication::screenRemoved, overlay, &QWidget::close);
        overlay->setWindowFlag(Qt::BypassWindowManagerHint);
        overlay->setGeometry(desktop);
        QScreen *target = QGuiApplication::screenAt(QCursor::pos());
        if (!target) target = QGuiApplication::primaryScreen();
        m_dialogScreen = target->geometry().translated(-desktop.topLeft());
        return true;
    }
    QRect dialogScreen() const override { return m_dialogScreen; }
    bool acquireInput() override
    {
        if (!m_overlay || m_backdrops.isEmpty()) return false;
        // Native grabs preserve Qt's child hit testing, unlike QWidget's
        // grabMouse(), which would route all clicks to the backdrop widget.
        auto *window = m_overlay->windowHandle();
        if (!window || !window->setKeyboardGrabEnabled(true)) return false;
        if (!window->setMouseGrabEnabled(true)) {
            window->setKeyboardGrabEnabled(false); return false;
        }
        m_grabbed = true;
        return true;
    }
    void releaseInput() override
    {
        if (!m_grabbed) return;
        m_overlay->windowHandle()->setMouseGrabEnabled(false);
        m_overlay->windowHandle()->setKeyboardGrabEnabled(false);
        m_grabbed = false;
    }
    void paint(QPainter &painter, qreal fade) override
    {
        for (const auto &backdrop : m_backdrops) {
            painter.setOpacity(1); painter.drawPixmap(backdrop.rect, backdrop.colour);
            painter.setOpacity(fade); painter.drawPixmap(backdrop.rect, backdrop.gray);
        }
    }
private:
    struct Backdrop { QRect rect; QPixmap colour, gray; };
    QList<Backdrop> m_backdrops;
    QWidget *m_overlay = nullptr;
    QRect m_dialogScreen;
    bool m_grabbed = false;
};
}
#ifdef XPLASMA_LAYER_SHELL
std::unique_ptr<PowerDesktop> waylandPowerDesktop();
#endif
std::unique_ptr<PowerDesktop> powerDesktopForPlatform()
{
    if (QGuiApplication::platformName() == QLatin1String("xcb")) return std::make_unique<X11Desktop>();
#ifdef XPLASMA_LAYER_SHELL
    if (QGuiApplication::platformName().startsWith(QLatin1String("wayland"))) return waylandPowerDesktop();
#endif
    return {};
}
}
