// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/editor/jobs.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace xpl::editor {

namespace {

class Worker : public QThread
{
    Q_OBJECT
public:
    std::function<bool(const JobContext &, QString *)> work;
    std::atomic_bool cancel{false};
    bool ok = false;
    QString error;

Q_SIGNALS:
    void said(const QString &line);
    void progressed(qint64 done, qint64 total);

protected:
    void run() override
    {
        JobContext context;
        context.say = [this](const QString &line) { Q_EMIT said(line); };
        context.bytes = [this](qint64 done, qint64 total) { Q_EMIT progressed(done, total); };
        context.cancel = &cancel;
        ok = work(context, &error);
    }
};

// While the work runs, Cancel -- the button, Escape, the title bar's close --
// only asks it to stop: the dialog stays (and stays responsive) till it has,
// rather than closing on a thread it would then have to wait for, frozen.
class JobDialog : public QDialog
{
public:
    using QDialog::QDialog;
    std::function<bool()> stopping;   // asks the work to stop; true while it's still running
    void reject() override
    {
        if (stopping && stopping())
            return;
        QDialog::reject();
    }
};

} // namespace

bool runJob(QWidget *parent, const QString &title, const std::function<bool(const JobContext &, QString *error)> &work, QString *error)
{
    JobDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setMinimumWidth(420);
    auto *layout = new QVBoxLayout(&dialog);
    auto *status = new QLabel(title + QLatin1String(" ..."));
    status->setWordWrap(true);
    auto *bar = new QProgressBar;
    bar->setRange(0, 0);   // busy, until there are bytes to count
    auto *details = new QPlainTextEdit;
    details->setReadOnly(true);
    details->setMaximumBlockCount(2000);
    details->setMinimumHeight(140);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    layout->addWidget(status);
    layout->addWidget(bar);
    layout->addWidget(details, 1);
    layout->addWidget(buttons);

    Worker worker;
    worker.work = work;
    QObject::connect(&worker, &Worker::said, &dialog, [&](const QString &line) {
        details->appendPlainText(line);
        if (!line.startsWith(QLatin1Char(' ')))
            status->setText(line);
    });
    QObject::connect(&worker, &Worker::progressed, &dialog, [&](qint64 done, qint64 total) {
        if (total <= 0) {
            bar->setRange(0, 0);
            return;
        }
        bar->setRange(0, 1000);
        bar->setValue(int(done * 1000 / total));
    });
    dialog.stopping = [&] {
        if (!worker.isRunning())
            return false;
        if (!worker.cancel) {
            worker.cancel = true;
            status->setText(QStringLiteral("Cancelling ... (past a point the changes can't be undone, so it finishes instead)"));
            buttons->setEnabled(false);
        }
        return true;
    };
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&worker, &QThread::finished, &dialog, &QDialog::accept);
    worker.start();
    dialog.exec();
    worker.wait();   // (finished by now: the dialog only closes once it has)
    if (!worker.ok && error)
        *error = worker.error;
    return worker.ok;
}

} // namespace xpl::editor

#include "jobs.moc"
