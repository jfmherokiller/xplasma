// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/editor/taskbartab.h"

#include "app/state.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

namespace xpl::editor {

TaskbarTab::TaskbarTab(QWidget *parent)
    : QWidget(parent)
    , m_options(TaskbarOptions::saved())
    , m_applied(m_options)
{
    auto *layout = new QVBoxLayout(this);

    auto *taskbar = new QGroupBox(QStringLiteral("Taskbar appearance"));
    auto *taskbarRows = new QVBoxLayout(taskbar);
    m_group = new QCheckBox(QStringLiteral("&Group similar taskbar buttons"));
    m_group->setToolTip(QStringLiteral("When the taskbar is full, a program's windows share one button."));
    taskbarRows->addWidget(m_group);
    layout->addWidget(taskbar);

    auto *tray = new QGroupBox(QStringLiteral("Notification area"));
    auto *trayRows = new QVBoxLayout(tray);
    auto *trayRow = new QHBoxLayout;
    m_hideInactive = new QCheckBox(QStringLiteral("&Hide inactive icons"));
    m_customize = new QPushButton(QStringLiteral("&Customize..."));
    trayRow->addWidget(m_hideInactive);
    trayRow->addStretch(1);
    trayRow->addWidget(m_customize);
    trayRows->addLayout(trayRow);
    m_power = new QCheckBox(QStringLiteral("Always show the &power meter (battery or UPS)"));
    m_power->setToolTip(QStringLiteral("XP's Power Options setting: the battery icon stays beside the clock, even on a "
                                       "desktop PC with a UPS or wireless devices."));
    trayRows->addWidget(m_power);
    layout->addWidget(tray);

    auto *notices = new QGroupBox(QStringLiteral("Notifications"));
    auto *noticeRows = new QVBoxLayout(notices);
    m_balloons = new QRadioButton(QStringLiteral("Show as &balloons from the notification area, one at a time"));
    m_popups = new QRadioButton(QStringLiteral("Show as Plasma &popups, stacked above the taskbar"));
    m_popups->setToolTip(QStringLiteral("Plasma's own notifications, in the look's colours: several at once, and "
                                        "they keep clear of the taskbar."));
    noticeRows->addWidget(m_balloons);
    noticeRows->addWidget(m_popups);
    auto *restart = new QLabel(QStringLiteral("Changing this restarts the taskbar."));
    restart->setEnabled(false);
    noticeRows->addWidget(restart);
    layout->addWidget(notices);

    auto *start = new QGroupBox(QStringLiteral("Start menu"));
    auto *startRows = new QVBoxLayout(start);
    m_search = new QCheckBox(QStringLiteral("Show a &search box (type to find programs)"));
    startRows->addWidget(m_search);
    layout->addWidget(start);
    layout->addStretch(1);

    showOptions();
    for (QCheckBox *box : {m_group, m_hideInactive, m_power, m_search})
        connect(box, &QCheckBox::toggled, this, &TaskbarTab::fromWidgets);
    connect(m_balloons, &QRadioButton::toggled, this, &TaskbarTab::fromWidgets);
    connect(m_customize, &QPushButton::clicked, this, &TaskbarTab::customize);
}

void TaskbarTab::showOptions()
{
    const QSignalBlocker a(m_group), b(m_hideInactive), c(m_search), d(m_balloons), e(m_popups), f(m_power);
    m_group->setChecked(m_options.groupSimilar);
    m_hideInactive->setChecked(m_options.hideInactive);
    m_customize->setEnabled(m_options.hideInactive);
    m_search->setChecked(m_options.startSearch);
    m_power->setChecked(m_options.showPower);
    m_balloons->setChecked(m_options.balloons);
    m_popups->setChecked(!m_options.balloons);
}

void TaskbarTab::fromWidgets()
{
    m_options.groupSimilar = m_group->isChecked();
    m_options.hideInactive = m_hideInactive->isChecked();
    m_options.startSearch = m_search->isChecked();
    m_options.showPower = m_power->isChecked();
    m_options.balloons = m_balloons->isChecked();
    m_customize->setEnabled(m_options.hideInactive);
    Q_EMIT changed();
}

void TaskbarTab::customize()
{
    // XP's Customize Notifications, as a list: what's checked hides behind
    // the arrow (Plasma shows the rest, and anything that needs attention).
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Customize Notifications"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *intro = new QLabel(QStringLiteral("Checked items are hidden behind the arrow in the notification area. "
                                            "Programs shown here are the ones running now."));
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto *list = new QListWidget;
    QStringList listed;
    for (const auto &entry : taskbaroptions::trayEntries()) {
        auto *item = new QListWidgetItem(entry.name, list);
        item->setData(Qt::UserRole, entry.id);
        item->setToolTip(entry.id);
        item->setCheckState(m_options.hiddenItems.contains(entry.id) ? Qt::Checked : Qt::Unchecked);
        listed << entry.id;
    }
    // (Hidden programs not running now: kept, and listed so they can be shown again.)
    for (const QString &id : std::as_const(m_options.hiddenItems))
        if (!listed.contains(id)) {
            auto *item = new QListWidgetItem(id + QStringLiteral(" (not running)"), list);
            item->setData(Qt::UserRole, id);
            item->setCheckState(Qt::Checked);
        }
    layout->addWidget(list);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.resize(380, 420);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QStringList hidden;
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->checkState() == Qt::Checked)
            hidden << list->item(i)->data(Qt::UserRole).toString();
    if (hidden != m_options.hiddenItems) {
        m_options.hiddenItems = hidden;
        Q_EMIT changed();
    }
}

bool TaskbarTab::save(QString *error)
{
    State state = State::load();
    if (m_options.isDefault())
        state.settings.remove(QLatin1String(kTaskbarOptionsKey));
    else
        state.settings.insert(QLatin1String(kTaskbarOptionsKey), m_options.toJson());
    return state.save(error);
}

} // namespace xpl::editor
