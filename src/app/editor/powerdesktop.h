// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QImage>
#include <QRect>
#include <QString>
#include <memory>
class QPainter;
class QWidget;
namespace xpl::editor {
// Platform boundary. The chooser, keyboard behavior, fade and action result
// are shared. X11 grabs and Wayland layer surfaces implement the same
// contract without replacing the dialog or dispatching power itself.
class PowerDesktop
{
public:
    virtual ~PowerDesktop() = default;
    virtual bool prepare(QWidget *overlay, QString *error) = 0;
    virtual QRect dialogScreen() const = 0; // in overlay coordinates
    virtual bool acquireInput() = 0;
    virtual void releaseInput() = 0;
    virtual void paint(QPainter &painter, qreal fade) = 0;
    static QImage grayscale(const QImage &source);
};
std::unique_ptr<PowerDesktop> powerDesktopForPlatform();
}
