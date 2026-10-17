// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/editor/powerdesktop.h"
#include <LayerShellQt/Window>
#include <QApplication>
#include <QCursor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>
#include <QEventLoop>
#include <QPainter>
#include <QScreen>
#include <QSocketNotifier>
#include <QTimer>
#include <QWidget>
#include <QWindow>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <vector>

namespace xpl::editor {
namespace {
QImage capture(QScreen *screen, QString *error)
{
    int descriptors[2];
    if (pipe2(descriptors, O_CLOEXEC | O_NONBLOCK) != 0) {
        if (error) *error = QStringLiteral("Could not open screenshot pipe");
        return {};
    }
    QEventLoop loop;
    QByteArray bytes;
    bool eof = false, replied = false, failed = false;
    QVariantMap metadata;
    constexpr qsizetype limit = 256 * 1024 * 1024;
    QSocketNotifier reader(descriptors[0], QSocketNotifier::Read);
    QObject::connect(&reader, &QSocketNotifier::activated, &loop, [&] {
        char buffer[65536];
        for (;;) {
            const auto count = ::read(descriptors[0], buffer, sizeof buffer);
            if (count > 0) {
                if (bytes.size() + count > limit) { failed = true; loop.quit(); return; }
                bytes.append(buffer, count);
            } else if (count == 0) {
                eof = true; reader.setEnabled(false);
                if (replied) loop.quit();
                return;
            } else if (errno == EINTR) continue;
            else if (errno == EAGAIN) return;
            else { failed = true; loop.quit(); return; }
        }
    });
    auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin.ScreenShot2"),
        QStringLiteral("/org/kde/KWin/ScreenShot2"), QStringLiteral("org.kde.KWin.ScreenShot2"),
        QStringLiteral("CaptureScreen"));
    {
        QDBusUnixFileDescriptor writer(descriptors[1]);
        message.setArguments({screen->name(), QVariantMap{{QStringLiteral("native-resolution"), true}},
                              QVariant::fromValue(writer)});
    }
    QDBusPendingCallWatcher watcher(QDBusConnection::sessionBus().asyncCall(message, 5000));
    message.setArguments({}); // Do not retain a writer: EOF terminates the read.
    ::close(descriptors[1]);
    QObject::connect(&watcher, &QDBusPendingCallWatcher::finished, &loop, [&] {
        QDBusPendingReply<QVariantMap> reply = watcher;
        replied = true;
        if (reply.isError()) {
            failed = true;
            if (error) *error = reply.error().message();
        } else metadata = reply.value();
        if (failed || eof) loop.quit();
    });
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, [&] { failed = true; loop.quit(); });
    timeout.start(6000);
    loop.exec();
    reader.setEnabled(false);
    ::close(descriptors[0]);
    const qint64 width = metadata.value(QStringLiteral("width")).toLongLong();
    const qint64 height = metadata.value(QStringLiteral("height")).toLongLong();
    const qint64 stride = metadata.value(QStringLiteral("stride")).toLongLong();
    const int format = metadata.value(QStringLiteral("format")).toInt();
    QImage result;
    if (!failed && eof && replied && metadata.value(QStringLiteral("type")) == QStringLiteral("raw")
        && width > 0 && width <= 32768 && height > 0 && height <= 32768
        && stride > 0 && stride <= limit / height && stride * height == bytes.size()
        && format > QImage::Format_Invalid && format < QImage::NImageFormats) {
        result = QImage(reinterpret_cast<const uchar *>(bytes.constData()), int(width), int(height),
                        stride, QImage::Format(format)).copy();
        const qreal scale = metadata.value(QStringLiteral("scale"), 1.0).toDouble();
        if (scale > 0 && scale <= 16) result.setDevicePixelRatio(scale);
    }
    if (result.isNull() && error && error->isEmpty())
        *error = QStringLiteral("KWin could not capture %1 (timeout or invalid image)").arg(screen->name());
    return result;
}
struct Backdrop {
    QPixmap colour, gray;
    void paint(QPainter &painter, const QRect &rect, qreal fade) const {
        painter.setOpacity(1); painter.drawPixmap(rect, colour);
        painter.setOpacity(fade); painter.drawPixmap(rect, gray);
    }
};
class ScreenCover final : public QWidget {
public:
    Backdrop backdrop;
    qreal fade = 0;
    void paintEvent(QPaintEvent *) override { QPainter painter(this); backdrop.paint(painter, rect(), fade); }
};
bool configure(QWidget *widget, QScreen *screen, bool keyboard)
{
    widget->setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    widget->setAttribute(Qt::WA_NativeWindow);
    widget->windowHandle()->setScreen(screen);
    auto *layer = LayerShellQt::Window::get(widget->windowHandle());
    if (!layer) return false;
    // Since 6.6 the layer has its own output property; older releases use QWindow.
    if (layer->metaObject()->indexOfProperty("screen") >= 0)
        layer->setProperty("screen", QVariant::fromValue(screen));
    layer->setLayer(LayerShellQt::Window::LayerOverlay);
    layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop) | LayerShellQt::Window::AnchorBottom
                      | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight);
    layer->setExclusiveZone(-1);
    layer->setKeyboardInteractivity(keyboard ? LayerShellQt::Window::KeyboardInteractivityExclusive
                                           : LayerShellQt::Window::KeyboardInteractivityNone);
    // KWin derives the window type from the layer-shell scope. Unknown scopes
    // become Normal and animate the whole captured desktop on opening/closing.
    // Utility surfaces are excluded by its scale, fade and fading-popup effects;
    // the shared chooser still controls the intentional grayscale transition.
    layer->setScope(QStringLiteral("utility"));
    widget->resize(screen->geometry().size());
    return true;
}
class WaylandDesktop final : public PowerDesktop {
public:
    ~WaylandDesktop() override { releaseInput(); }
    bool prepare(QWidget *overlay, QString *error) override {
        m_overlay = overlay;
        auto *target = QGuiApplication::screenAt(QCursor::pos());
        if (!target) target = QGuiApplication::primaryScreen();
        if (!target) return false;
        for (auto *screen : QGuiApplication::screens()) {
            const QImage source = capture(screen, error);
            if (source.isNull()) return false;
            Backdrop backdrop{QPixmap::fromImage(source), QPixmap::fromImage(grayscale(source))};
            if (screen == target) m_main = backdrop;
            else {
                auto cover = std::make_unique<ScreenCover>();
                cover->backdrop = backdrop;
                if (!configure(cover.get(), screen, false)) return false;
                m_covers.push_back(std::move(cover));
            }
            QObject::connect(screen, &QScreen::geometryChanged, overlay, &QWidget::close);
        }
        QObject::connect(qApp, &QGuiApplication::screenAdded, overlay, &QWidget::close);
        QObject::connect(qApp, &QGuiApplication::screenRemoved, overlay, &QWidget::close);
        if (!configure(overlay, target, true)) {
            if (error) *error = QStringLiteral("Wayland layer shell is unavailable");
            return false;
        }
        m_rect = QRect(QPoint(), target->geometry().size());
        return true;
    }
    QRect dialogScreen() const override { return m_rect; }
    bool acquireInput() override {
        for (auto &cover : m_covers) cover->show();
        return true; // The compositor owns focus and input routing for layer surfaces.
    }
    void releaseInput() override {
        for (auto &cover : m_covers) cover->hide();
        if (m_overlay) m_overlay->hide();
    }
    void paint(QPainter &painter, qreal fade) override {
        m_main.paint(painter, m_overlay->rect(), fade);
        for (auto &cover : m_covers) {
            if (cover->fade != fade) { cover->fade = fade; cover->update(); }
        }
    }
private:
    QWidget *m_overlay = nullptr;
    QRect m_rect;
    Backdrop m_main;
    std::vector<std::unique_ptr<ScreenCover>> m_covers;
};
}
std::unique_ptr<PowerDesktop> waylandPowerDesktop() { return std::make_unique<WaylandDesktop>(); }
}
