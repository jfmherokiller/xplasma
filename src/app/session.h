// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The running Plasma session, as applying a look talks to it: its host
// programs (kwriteconfig6, the plasma-apply-* tools, systemctl), plasmashell's
// scripting interface and KWin, over D-Bus. One seam, so the tests can see
// what an apply would do without a desktop to do it to.
#include "app/host.h"

#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>

#include <functional>
#include <optional>

namespace xpl {

class Session
{
public:
    virtual ~Session() = default;

    // A host program, as host::run.
    virtual host::Result run(const QStringList &argv) = 0;
    // plasmashell's org.kde.PlasmaShell.evaluateScript; its print() output,
    // or nothing with *error.
    virtual std::optional<QString> script(const QString &js, QString *error = nullptr) = 0;
    // A D-Bus method call or signal on the session bus.
    virtual bool call(const QString &service, const QString &path, const QString &interface, const QString &method,
                      const QVariantList &arguments = {}) = 0;
    virtual void signal(const QString &path, const QString &interface, const QString &name, const QVariantList &arguments = {}) = 0;
    // A D-Bus method call's reply (its first value), or nothing: no such
    // service, an error -- or a session that can't ask (the tests').
    virtual std::optional<QVariant> query(const QString &service, const QString &path, const QString &interface, const QString &method,
                                          const QVariantList &arguments = {})
    {
        Q_UNUSED(service) Q_UNUSED(path) Q_UNUSED(interface) Q_UNUSED(method) Q_UNUSED(arguments)
        return std::nullopt;
    }
    // Whether plasmashell's scripting interface answers within `ms` -- one
    // short call: a shell that's hung must cost a moment, not a minute.
    virtual bool shellAnswers(int ms)
    {
        Q_UNUSED(ms)
        return script(QStringLiteral("print('up')")).value_or(QString()) == QLatin1String("up");
    }
    // A host program left running on its own: in `environment` (KEY=VALUE
    // lines) if given, else this program's -- either way with this
    // program's QT_PLUGIN_PATH (XPlasma's, or none). Its output goes to
    // `log` if given (the last run's kept beside it as .old), else nowhere.
    virtual bool startDetached(const QStringList &argv, const QStringList &environment = {}, const QString &log = {}) = 0;

    // Conveniences over those.
    bool writeConfig(const QString &file, const QStringList &groups, const QString &key, const QString &value,
                     bool notify = true);
    bool deleteConfig(const QString &file, const QStringList &groups, const QString &key, bool notify = true);
    QString readConfig(const QString &file, const QStringList &groups, const QString &key);
    void reconfigureKWin();
    // Stops plasmashell, runs `whileStopped` (plasmashell writes its layout
    // back when it quits, so the layout is edited with it down), starts it,
    // and waits for its scripting interface. Through systemd's user unit
    // where the session has it; otherwise (a session without systemd:
    // Slackware's, Gentoo's, FreeBSD's...) quit over D-Bus and started
    // again. Asked nicely first; a shell still there 20 s later -- hung on
    // its way out, as one did in Mesa tearing down its GL context -- is
    // terminated, then killed.
    void restartPlasmaShell(const std::function<void()> &whileStopped = {});
    // Whether plasmashell's scripting interface answered within `ms`.
    bool waitForPlasmaShell(int ms = 20000);

    // How long a shell asked to quit has before it's made to (ms).
    int stopDeadlineMs = 20000;
};

// The real one: host::run, QtDBus.
class LiveSession : public Session
{
public:
    host::Result run(const QStringList &argv) override;
    std::optional<QString> script(const QString &js, QString *error = nullptr) override;
    bool shellAnswers(int ms) override;
    bool call(const QString &service, const QString &path, const QString &interface, const QString &method,
              const QVariantList &arguments = {}) override;
    void signal(const QString &path, const QString &interface, const QString &name, const QVariantList &arguments = {}) override;
    std::optional<QVariant> query(const QString &service, const QString &path, const QString &interface, const QString &method,
                                  const QVariantList &arguments = {}) override;
    bool startDetached(const QStringList &argv, const QStringList &environment = {}, const QString &log = {}) override;
};

} // namespace xpl
