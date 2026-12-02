// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QtGlobal>

namespace Qqk::Core
{
QString defaultSocketPath(QString *error)
{
    const QString override = qEnvironmentVariable("QQK_SOCKET");
    QString path;

    if (!override.isEmpty()) {
        path = override;
    } else {
        const QString runtimeDirectory = qEnvironmentVariable("XDG_RUNTIME_DIR");
        if (runtimeDirectory.isEmpty()) {
            if (error) {
                *error = QStringLiteral("XDG_RUNTIME_DIR is not set; use QQK_SOCKET or --socket <path>");
            }
            return {};
        }
        path = QDir(runtimeDirectory).filePath(QStringLiteral("qqk/daemon.sock"));
    }

    if (QFile::encodeName(path).size() >= MaxSocketPathLength) {
        if (error) {
            *error = QStringLiteral("socket path is too long (%1 bytes; limit %2): %3")
                         .arg(QFile::encodeName(path).size())
                         .arg(MaxSocketPathLength)
                         .arg(path);
        }
        return {};
    }

    return path;
}

bool ensureSocketDirectory(const QString &socketPath, QString *error)
{
    const QFileInfo info(socketPath);
    const QString directory = info.absolutePath();

    if (!QDir().mkpath(directory)) {
        if (error) {
            *error = QStringLiteral("cannot create socket directory: %1").arg(directory);
        }
        return false;
    }

    if (!QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
        if (error) {
            *error = QStringLiteral("cannot secure socket directory: %1").arg(directory);
        }
        return false;
    }

    return true;
}

QString daemonLockPath(const QString &socketPath)
{
    return QFileInfo(socketPath).absoluteDir().filePath(QStringLiteral("daemon.lock"));
}
} // namespace Qqk::Core
