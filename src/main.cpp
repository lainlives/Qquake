// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "qquake_version.h"

#include "bridge/bridge.h"
#include "cli/doctor.h"
#include "core/paths.h"
#include "daemon/daemon.h"
#include "proto/version.h"
#include "ui/guimain.h"

#include <QApplication>
#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QTextStream>

namespace
{
constexpr int ExitSuccess = 0;
constexpr int ExitUsage = 64;
constexpr int ExitUnavailable = 69;

void printUsage(QTextStream &out)
{
    out << "Usage: qqk <command> [options]\n"
        << "\n"
        << "Commands:\n"
        << "  gui        Open the desktop client (default when no command is given)\n"
        << "  version    Print the Qquake and protocol versions\n"
        << "  daemon     Run the headless terminal daemon\n"
        << "  bridge     Relay stdin/stdout to the daemon (used over SSH)\n"
        << "  doctor     Print socket, runtime, and SSH diagnostics\n"
        << "  help       Show this help\n"
        << "\n"
        << "Daemon options:\n"
        << "  --socket <path>    Override the local daemon socket\n"
        << "  --foreground       Run in the foreground (default)\n"
        << "\n"
        << "The GUI, daemon, bridge, and doctor accept --socket <path>.\n";
}

void printVersion(QTextStream &out)
{
    out << "qqk " << QQK_VERSION << "\n"
        << "protocol " << Qqk::Proto::ProtocolMajor << "." << Qqk::Proto::ProtocolMinor << "\n";
}

bool parseSocketOption(const QStringList &arguments, QString *socketPath, QString *error)
{
    for (int index = 2; index < arguments.size(); ++index) {
        const QString argument = arguments.at(index);
        if (argument == QStringLiteral("--socket")) {
            if (index + 1 >= arguments.size()) {
                *error = QStringLiteral("--socket requires a path");
                return false;
            }
            *socketPath = arguments.at(index + 1);
            ++index;
        } else if (argument.startsWith(QStringLiteral("--socket="))) {
            *socketPath = argument.mid(QStringLiteral("--socket=").size());
        }
    }
    return true;
}

QString resolveSocketPath(const QString &requested, QTextStream &err)
{
    if (!requested.isEmpty()) {
        return requested;
    }

    QString error;
    const QString path = Qqk::Core::defaultSocketPath(&error);
    if (path.isEmpty()) {
        err << "qqk: " << error << "\n";
    }
    return path;
}

int runDaemon(QCoreApplication &app, const QStringList &arguments)
{
    QTextStream err(stderr);

    QString requestedSocket;
    QString error;
    if (!parseSocketOption(arguments, &requestedSocket, &error)) {
        err << "qqk: " << error << "\n";
        return ExitUsage;
    }

    const QString socketPath = resolveSocketPath(requestedSocket, err);
    if (socketPath.isEmpty()) {
        return ExitUnavailable;
    }

    Qqk::Daemon::Daemon daemon(socketPath);
    if (!daemon.start(&error)) {
        err << "qqk: " << error << "\n";
        return ExitUnavailable;
    }

    return app.exec();
}

int runBridge(const QStringList &arguments)
{
    QTextStream err(stderr);

    QString requestedSocket;
    QString error;
    if (!parseSocketOption(arguments, &requestedSocket, &error)) {
        err << "qqk: " << error << "\n";
        return ExitUsage;
    }

    const QString socketPath = resolveSocketPath(requestedSocket, err);
    if (socketPath.isEmpty()) {
        return ExitUnavailable;
    }

    return Qqk::Bridge::run(socketPath);
}

int runDoctor(const QStringList &arguments)
{
    QTextStream err(stderr);

    QString requestedSocket;
    QString error;
    if (!parseSocketOption(arguments, &requestedSocket, &error)) {
        err << "qqk: " << error << "\n";
        return ExitUsage;
    }

    const QString socketPath = resolveSocketPath(requestedSocket, err);
    if (socketPath.isEmpty()) {
        return ExitUnavailable;
    }

    return Qqk::Cli::runDoctor(socketPath);
}
} // namespace

int main(int argc, char *argv[])
{
    const QString firstArgument = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();

    if (firstArgument.isEmpty() || firstArgument == QStringLiteral("--gui") || firstArgument == QStringLiteral("gui")) {
        QApplication app(argc, argv);
        QCoreApplication::setApplicationName(QStringLiteral("qqk"));
        QCoreApplication::setApplicationVersion(QStringLiteral(QQK_VERSION));
        QCoreApplication::setOrganizationName(QStringLiteral("Qquake"));
        return Qqk::Ui::run(app, app.arguments());
    }

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("qqk"));
    QCoreApplication::setApplicationVersion(QStringLiteral(QQK_VERSION));
    QCoreApplication::setOrganizationName(QStringLiteral("Qquake"));

    const QStringList arguments = app.arguments();
    QTextStream out(stdout);

    const QString command = arguments.at(1);

    if (command == QStringLiteral("version") || command == QStringLiteral("--version") || command == QStringLiteral("-v")) {
        printVersion(out);
        return ExitSuccess;
    }

    if (command == QStringLiteral("help") || command == QStringLiteral("--help") || command == QStringLiteral("-h")) {
        printUsage(out);
        return ExitSuccess;
    }

    if (command == QStringLiteral("daemon")) {
        if (arguments.contains(QStringLiteral("--help")) || arguments.contains(QStringLiteral("-h"))) {
            printUsage(out);
            return ExitSuccess;
        }
        return runDaemon(app, arguments);
    }

    if (command == QStringLiteral("bridge")) {
        if (arguments.contains(QStringLiteral("--help")) || arguments.contains(QStringLiteral("-h"))) {
            printUsage(out);
            return ExitSuccess;
        }
        return runBridge(arguments);
    }

    if (command == QStringLiteral("doctor")) {
        if (arguments.contains(QStringLiteral("--help")) || arguments.contains(QStringLiteral("-h"))) {
            printUsage(out);
            return ExitSuccess;
        }
        return runDoctor(arguments);
    }

    QTextStream err(stderr);
    err << "qqk: unknown command '" << command << "'\n";
    printUsage(err);
    return ExitUsage;
}
