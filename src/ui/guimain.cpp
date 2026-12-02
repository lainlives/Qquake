// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "ui/guimain.h"

#include "client/connection.h"
#include "core/paths.h"
#include "ui/mainwindow.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QPalette>
#include <QProcess>
#include <QStyleFactory>
#include <QThread>
#include <QTextStream>

namespace Qqk::Ui
{
namespace
{
constexpr int ExitUnavailable = 69;

QString resolveSocketPath(const QStringList &arguments, QTextStream &err)
{
    QString socketPath;
    for (int index = 2; index < arguments.size(); ++index) {
        const QString argument = arguments.at(index);
        if (argument == QStringLiteral("--socket")) {
            if (index + 1 >= arguments.size()) {
                err << "qqk: --socket requires a path\n";
                return {};
            }
            socketPath = arguments.at(index + 1);
            ++index;
        } else if (argument.startsWith(QStringLiteral("--socket="))) {
            socketPath = argument.mid(QStringLiteral("--socket=").size());
        }
    }

    if (!socketPath.isEmpty()) {
        return socketPath;
    }

    QString error;
    socketPath = Qqk::Core::defaultSocketPath(&error);
    if (socketPath.isEmpty()) {
        err << "qqk: " << error << "\n";
    }
    return socketPath;
}

void applyDarkPalette(QApplication &app)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QPalette palette;
    palette.setColor(QPalette::Window, QColor(0x18, 0x1A, 0x20));
    palette.setColor(QPalette::WindowText, QColor(0xE6, 0xE6, 0xE6));
    palette.setColor(QPalette::Base, QColor(0x10, 0x12, 0x16));
    palette.setColor(QPalette::AlternateBase, QColor(0x1E, 0x22, 0x2A));
    palette.setColor(QPalette::Text, QColor(0xE6, 0xE6, 0xE6));
    palette.setColor(QPalette::Button, QColor(0x22, 0x26, 0x2E));
    palette.setColor(QPalette::ButtonText, QColor(0xE6, 0xE6, 0xE6));
    palette.setColor(QPalette::Highlight, QColor(0x3D, 0x6E, 0xB5));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(palette);
}

void startLocalDaemon(const QString &socketPath)
{
    if (QFileInfo::exists(socketPath)) {
        return;
    }

    QProcess::startDetached(QCoreApplication::applicationFilePath(), {QStringLiteral("daemon"), QStringLiteral("--socket"), socketPath});

    QElapsedTimer timer;
    timer.start();
    while (!QFileInfo::exists(socketPath) && timer.elapsed() < 3000) {
        QThread::msleep(50);
    }
}
} // namespace

int run(QApplication &app, const QStringList &arguments)
{
    QTextStream err(stderr);
    const QString socketPath = resolveSocketPath(arguments, err);
    if (socketPath.isEmpty()) {
        return ExitUnavailable;
    }

    applyDarkPalette(app);
    startLocalDaemon(socketPath);

    auto *connection = new Qqk::Client::Connection(socketPath, &app);
    auto *window = new MainWindow(connection);
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->show();

    connection->start();
    return app.exec();
}
} // namespace Qqk::Ui
