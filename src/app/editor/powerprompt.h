// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDialog>
#include <QJsonObject>
#include "app/editor/powerdesktop.h"

class QAbstractButton;
class QScreen;
class QVariantAnimation;
namespace xpl::editor {
// Presentation and X11 input ownership only. The caller dispatches the
// returned action through Plasma's SessionManagement after this exits.
class PowerPrompt : public QDialog
{
    Q_OBJECT
public:
    PowerPrompt(const QJsonObject &art, const QStringList &capabilities, bool desktopOverlay, QWidget *parent = nullptr);
    ~PowerPrompt() override;
    bool prepareDesktop(QString *error);
    QString selectedAction() const { return m_action; }
public Q_SLOTS:
    void done(int result) override;
protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;
private:
    void select(const QString &action);
    void updateSleep(bool shift);
    std::unique_ptr<PowerDesktop> m_desktop;
    QStringList m_capabilities;
    QString m_action;
    QWidget *m_card;
    QAbstractButton *m_sleep;
    bool m_shift = false;
    qreal m_fade = 0;
};
int runPowerPrompt(const QString &themeFile, const QStringList &capabilities);
}
