// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "cli/doctor.h"

#include "proto/version.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QTextStream>

namespace Qqk::Cli
{
int runDoctor(const QString &socketPath)
{
    QTextStream out(stdout);

    out << "qqk " << QCoreApplication::applicationVersion() << "\n";
    out << "protocol " << Qqk::Proto::ProtocolMajor << "." << Qqk::Proto::ProtocolMinor << "\n";
    out << "qt " << qVersion() << "\n";
    out << "socket " << socketPath << "\n";
    const bool socketExists = QFileInfo::exists(socketPath);
    out << "socket-exists " << (socketExists ? "yes" : "no") << "\n";

    if (socketExists) {
        QLocalSocket socket;
        socket.connectToServer(socketPath);
        if (socket.waitForConnected(500)) {
            out << "connect ok\n";
        } else {
            out << "connect " << socket.errorString() << "\n";
        }
    } else {
        out << "connect not-running\n";
    }

    const QString ssh = QStandardPaths::findExecutable(QStringLiteral("ssh"));
    out << "ssh " << (ssh.isEmpty() ? QStringLiteral("missing") : ssh) << "\n";
    return 0;
}
} // namespace Qqk::Cli
