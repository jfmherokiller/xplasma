// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// XPlasma Properties' Taskbar and Start Menu tab (XP's Taskbar and Start
// Menu Properties, the parts that mean something here, and what this fork
// brings over from Plasma: Plasma's notification popups, a Start menu
// search box). Every option off by default: the desktop stays XP's.
#include "app/taskbaroptions.h"

#include <QWidget>

class QCheckBox;
class QPushButton;
class QRadioButton;

namespace xpl::editor {

class TaskbarTab : public QWidget
{
    Q_OBJECT
public:
    explicit TaskbarTab(QWidget *parent = nullptr);

    TaskbarOptions options() const { return m_options; }
    bool pending() const { return m_options != m_applied; }
    // Kept in State's settings (an apply of the look, run after, uses them).
    bool save(QString *error = nullptr);
    // After an apply: what's on the taskbar now.
    void applied() { m_applied = m_options; }

Q_SIGNALS:
    void changed();

private:
    void fromWidgets();
    void showOptions();
    void customize();

    TaskbarOptions m_options, m_applied;
    QCheckBox *m_group, *m_hideInactive, *m_power, *m_search;
    QPushButton *m_customize;
    QRadioButton *m_balloons, *m_popups;
};

} // namespace xpl::editor
