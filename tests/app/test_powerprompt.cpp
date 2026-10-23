// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/editor/powerprompt.h"
#include "app/look.h"
#include "app/paths.h"
#include "app/powerdialog.h"
#include "app/state.h"
#include <QAbstractButton>
#include <QApplication>
#include <QFileInfo>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QJsonDocument>
#include <QProcess>
#include <QScreen>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#ifdef XPLASMA_TEST_X11
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#undef KeyPress
#undef KeyRelease
#endif
using namespace xpl;
class TestPowerPrompt : public QObject
{
    Q_OBJECT
    QTemporaryDir scratch;
    QJsonObject art;
    const QStringList capabilities{QStringLiteral("suspend"), QStringLiteral("hibernate"), QStringLiteral("shutdown"), QStringLiteral("reboot")};
private Q_SLOTS:
    void initTestCase()
    {
        const QString iso = State::load().media;
        const auto look = Look::fromStyle(paths::themes() + QLatin1String("/Luna/luna.msstyles"));
        if (iso.isEmpty() || !look) QSKIP("XP media and Luna needed for artwork tests");
        qputenv("HOME", QFile::encodeName(scratch.path()));
        State state; state.media = iso; state.save();
        QString error;
        art = writePowerDialog(*look, scratch.filePath(QStringLiteral("art")), &error);
        QVERIFY2(!art.isEmpty(), qPrintable(error));
    }
    void grayscale()
    {
        QImage image(3, 1, QImage::Format_ARGB32);
        image.setDevicePixelRatio(2);
        image.setPixel(0, 0, qRgba(255, 0, 0, 128));
        image.setPixel(1, 0, qRgb(20, 140, 250));
        image.setPixel(2, 0, qRgb(70, 70, 70));
        const auto gray = editor::PowerDesktop::grayscale(image);
        QCOMPARE(gray.devicePixelRatio(), 2.0);
        QCOMPARE(qAlpha(gray.pixel(0, 0)), 128);
        for (int x = 0; x < 3; ++x) {
            QCOMPARE(qRed(gray.pixel(x, 0)), qGreen(gray.pixel(x, 0)));
            QCOMPARE(qRed(gray.pixel(x, 0)), qBlue(gray.pixel(x, 0)));
        }
        QCOMPARE(gray.pixel(2, 0), image.pixel(2, 0));
        QCOMPARE(qRed(image.pixel(0, 0)), 255); // input retained for the fade
    }
    void keyboardAndCancel()
    {
        editor::PowerPrompt dialog(art, capabilities, false);
        dialog.show();
        QSignalSpy accepted(&dialog, &QDialog::accepted), rejected(&dialog, &QDialog::rejected);
        QTest::keyClick(&dialog, Qt::Key_Return);
        QCOMPARE(rejected.count(), 1); QCOMPARE(accepted.count(), 0);
        QVERIFY(dialog.selectedAction().isEmpty());
        dialog.show();
        QTest::keyClick(&dialog, Qt::Key_Escape);
        QCOMPARE(rejected.count(), 2);
    }
    void choices()
    {
        for (const auto &name : {QStringLiteral("sleep"), QStringLiteral("off"), QStringLiteral("restart")}) {
            editor::PowerPrompt dialog(art, capabilities, false);
            dialog.show();
            auto *button = dialog.findChild<QAbstractButton *>(name);
            QVERIFY(button);
            QTest::mouseClick(button, Qt::LeftButton);
            QCOMPARE(dialog.result(), int(QDialog::Accepted));
            QCOMPARE(dialog.selectedAction(), name == QLatin1String("sleep") ? QStringLiteral("suspend")
                : name == QLatin1String("off") ? QStringLiteral("shutdown") : QStringLiteral("reboot"));
        }
    }
    void hibernateAndCapabilities()
    {
        editor::PowerPrompt dialog(art, capabilities, false);
        dialog.show();
        auto *sleep = dialog.findChild<QAbstractButton *>(QStringLiteral("sleep"));
        QTest::keyPress(&dialog, Qt::Key_Shift);
        QCOMPARE(sleep->text(), QStringLiteral("&Hibernate"));
        QTest::keyRelease(&dialog, Qt::Key_Shift);
        QCOMPARE(sleep->text(), QStringLiteral("&Stand By"));
        QTest::keyPress(&dialog, Qt::Key_Shift);
        QTest::mouseClick(sleep, Qt::LeftButton, Qt::ShiftModifier);
        QCOMPARE(dialog.selectedAction(), QStringLiteral("hibernate"));
        editor::PowerPrompt limited(art, {QStringLiteral("hibernate")}, false);
        limited.show();
        QVERIFY(!limited.findChild<QAbstractButton *>(QStringLiteral("off"))->isEnabled());
        QTest::keyClick(&limited, Qt::Key_U);
        QVERIFY(limited.selectedAction().isEmpty()); QVERIFY(limited.isVisible());
        QTest::keyClick(&limited, Qt::Key_H);
        QCOMPARE(limited.selectedAction(), QStringLiteral("hibernate"));
    }
    void screenshot()
    {
        const QString output = qEnvironmentVariable("XPLASMA_SHEETS");
        if (output.isEmpty()) return;
        editor::PowerPrompt dialog(art, capabilities, false);
        dialog.show(); QTest::qWait(100);
        QVERIFY(dialog.grab().save(output + QLatin1String("/power-prompt.png")));
    }
    void nativeInput()
    {
#ifdef XPLASMA_TEST_X11
        if (!qEnvironmentVariableIsSet("XPLASMA_TEST_LIVE_DESKTOP") || QGuiApplication::platformName() != QLatin1String("xcb"))
            QSKIP("opt-in X11 integration test");
        Display *display = XOpenDisplay(nullptr);
        QVERIFY(display);
        const Window root = DefaultRootWindow(display);
        // Exercise real server delivery, not QtTest's direct widget events.
        for (const bool mouseCancel : {false, true}) {
            editor::PowerPrompt dialog(art, capabilities, true);
            QString error;
            QVERIFY2(dialog.prepareDesktop(&error), qPrintable(error));
            bool checked = false;
            QTimer::singleShot(1200, &dialog, [&] {
                const int keyboard = XGrabKeyboard(display, root, False, GrabModeAsync, GrabModeAsync, CurrentTime);
                if (keyboard == GrabSuccess) XUngrabKeyboard(display, CurrentTime);
                const int pointer = XGrabPointer(display, root, False, ButtonPressMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
                if (pointer == GrabSuccess) XUngrabPointer(display, CurrentTime);
                QCOMPARE(keyboard, AlreadyGrabbed);
                QCOMPARE(pointer, AlreadyGrabbed);
                const QImage rendered = dialog.grab().toImage();
                const auto *card = dialog.findChild<QAbstractButton *>(QStringLiteral("cancel"))->parentWidget();
                const qreal scale = rendered.devicePixelRatio();
                const QRect box(QPoint(qRound(card->x() * scale), qRound(card->y() * scale)),
                                QSize(qRound(card->width() * scale), qRound(card->height() * scale)));
                int coloured = 0;
                for (int y = 0; y < rendered.height(); y += 17) {
                    for (int x = 0; x < rendered.width(); x += 19) {
                        const auto pixel = rendered.pixel(x, y);
                        const bool gray = qRed(pixel) == qGreen(pixel) && qGreen(pixel) == qBlue(pixel);
                        if (box.contains(x, y)) { if (!gray) ++coloured; }
                        else QVERIFY(gray);
                    }
                }
                QVERIFY(coloured > 0); // only the dialog stays coloured
                checked = true;
                if (mouseCancel) {
                    auto *cancel = dialog.findChild<QAbstractButton *>(QStringLiteral("cancel"));
                    const QPoint point = cancel->mapToGlobal(cancel->rect().center());
                    XTestFakeMotionEvent(display, -1, point.x(), point.y(), CurrentTime);
                    XTestFakeButtonEvent(display, 1, True, CurrentTime);
                    XTestFakeButtonEvent(display, 1, False, CurrentTime);
                } else {
                    const auto key = XKeysymToKeycode(display, XK_Escape);
                    XTestFakeKeyEvent(display, key, True, CurrentTime);
                    XTestFakeKeyEvent(display, key, False, CurrentTime);
                }
                XFlush(display);
            });
            bool timedOut = false;
            QTimer::singleShot(4000, &dialog, [&] { timedOut = true; dialog.reject(); });
            QCOMPARE(dialog.exec(), int(QDialog::Rejected));
            QVERIFY(checked); QVERIFY(!timedOut); QVERIFY(dialog.selectedAction().isEmpty());
            QCOMPARE(XGrabKeyboard(display, root, False, GrabModeAsync, GrabModeAsync, CurrentTime), GrabSuccess);
            XUngrabKeyboard(display, CurrentTime);
            QCOMPARE(XGrabPointer(display, root, False, ButtonPressMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime), GrabSuccess);
            XUngrabPointer(display, CurrentTime); XSync(display, False);
        }
        // A separate process owns production grabs. Even abrupt termination
        // must release them, without an application-level cleanup callback.
        QFile theme(scratch.filePath(QStringLiteral("theme.json")));
        QVERIFY(theme.open(QIODevice::WriteOnly));
        theme.write(QJsonDocument(QJsonObject{{QStringLiteral("powerDialog"), art}}).toJson());
        theme.close();
        QProcess helper;
        helper.start(QCoreApplication::applicationDirPath() + QLatin1String("/../../src/app/xplasma-power"),
                     {QStringLiteral("--power-dialog"), theme.fileName(), QStringLiteral("--power-capabilities"), QStringLiteral("suspend")});
        QVERIFY(helper.waitForStarted());
        QTest::qWait(1000);
        const int keyboard = XGrabKeyboard(display, root, False, GrabModeAsync, GrabModeAsync, CurrentTime);
        if (keyboard == GrabSuccess) XUngrabKeyboard(display, CurrentTime);
        helper.kill();
        QVERIFY(helper.waitForFinished());
        QCOMPARE(keyboard, AlreadyGrabbed);
        QCOMPARE(XGrabKeyboard(display, root, False, GrabModeAsync, GrabModeAsync, CurrentTime), GrabSuccess);
        XUngrabKeyboard(display, CurrentTime);
        QCOMPARE(XGrabPointer(display, root, False, ButtonPressMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime), GrabSuccess);
        XUngrabPointer(display, CurrentTime); XSync(display, False);
        XCloseDisplay(display);
#else
        QSKIP("XTest development libraries not available");
#endif
    }
};
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QFontDatabase::families();
    TestPowerPrompt test;
    return QTest::qExec(&test, argc, argv);
}
#include "test_powerprompt.moc"
