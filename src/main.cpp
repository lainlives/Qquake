// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "qquake_version.h"
#include "proto/version.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QTextStream>

namespace
{
constexpr int ExitSuccess = 0;
constexpr int ExitUsage = 64;

void printUsage(QTextStream &out)
{
    out << "Usage: qqk <command> [options]\n"
        << "\n"
        << "Commands:\n"
        << "  version    Print the Qquake and protocol versions\n"
        << "  help       Show this help\n"
        << "\n"
        << "M0 bootstrap: the daemon, bridge, and GUI are not implemented yet.\n";
}

void printVersion(QTextStream &out)
{
    out << "qqk " << QQK_VERSION << "\n"
        << "protocol " << Qqk::Proto::ProtocolMajor << "." << Qqk::Proto::ProtocolMinor << "\n";
}
} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("qqk"));
    QCoreApplication::setApplicationVersion(QStringLiteral(QQK_VERSION));
    QCoreApplication::setOrganizationName(QStringLiteral("Qquake"));

    const QStringList arguments = app.arguments();
    QTextStream out(stdout);
    QTextStream err(stderr);

    if (arguments.size() == 1) {
        printUsage(out);
        return ExitSuccess;
    }

    const QString command = arguments.at(1);

    if (command == QStringLiteral("version") || command == QStringLiteral("--version") || command == QStringLiteral("-v")) {
        printVersion(out);
        return ExitSuccess;
    }

    if (command == QStringLiteral("help") || command == QStringLiteral("--help") || command == QStringLiteral("-h")) {
        printUsage(out);
        return ExitSuccess;
    }

    err << "qqk: unknown command '" << command << "'\n";
    printUsage(err);
    return ExitUsage;
}
