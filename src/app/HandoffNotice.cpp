#include "HandoffNotice.h"

#include "SingleInstance.h"
#include "core/urlutil.h"

#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace Lane
{

QStringList handoffLinks(const QStringList &args)
{
    QStringList links;
    for (const QString &arg : args.mid(1)) {
        if (!arg.startsWith(QLatin1Char('-'))) {
            const QString inner = unwrapLaneUrl(arg);
            links << (inner.isEmpty() ? arg : inner);
        }
    }
    return links;
}

void showHandoffNotice(const QStringList &args)
{
    QStringList links = handoffLinks(args);

    QDialog dialog;
    dialog.setWindowTitle(QStringLiteral("Lane"));
    dialog.resize(520, 240);
    auto *layout = new QVBoxLayout(&dialog);

#if defined(Q_OS_WIN)
    const QString tool = QStringLiteral("Task Manager");
#elif defined(Q_OS_MACOS)
    const QString tool = QStringLiteral("Activity Monitor");
#else
    const QString tool = QStringLiteral("your system monitor");
#endif
    auto *message = new QLabel;
    message->setWordWrap(true);
    layout->addWidget(message);

    auto *box = new QPlainTextEdit;
    box->setReadOnly(true);
    box->setTabChangesFocus(true);
    box->setAccessibleName(QStringLiteral("Links that did not open"));
    layout->addWidget(box);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto *copy = buttons->addButton(QStringLiteral("Copy link"), QDialogButtonBox::ActionRole);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    // Stays open: on Linux the clipboard can empty when its owner exits.
    QObject::connect(copy, &QPushButton::clicked, &dialog,
                     [&links] { QGuiApplication::clipboard()->setText(links.join(QLatin1Char('\n'))); });

    const auto show = [&links, &tool, message, box, copy] {
        message->setText((links.isEmpty()
                              ? QStringLiteral("Lane is already running but did not answer.\n\n"
                                               "If this keeps happening, end the running Lane in %1, then start Lane again.")
                              : QStringLiteral("Lane is already running but did not answer, so your link may not have opened.\n\n"
                                               "If this keeps happening, end the running Lane in %1, then open the link again."))
                             .arg(tool));
        box->setPlainText(links.join(QLatin1Char('\n')));
        box->setVisible(!links.isEmpty());
        copy->setVisible(!links.isEmpty());
    };
    show();

    // One window for many clicks: later failures hand their links to it.
    SingleInstance open;
    open.socketSuffix = QStringLiteral("-notice");
    open.onMessage = [&](const QJsonObject &payload) {
        QStringList theirs;
        for (const auto &arg : payload.value(QStringLiteral("args")).toArray()) {
            theirs << arg.toString();
        }
        links += handoffLinks(theirs);
        show();
        dialog.raise();
        dialog.activateWindow();
    };
    if (!open.claim() && open.failure.isEmpty()) {
        return;
    }
    dialog.exec();
}

} // namespace Lane
