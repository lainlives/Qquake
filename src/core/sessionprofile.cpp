// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/sessionprofile.h"

#include <QDir>
#include <QFileInfo>
#include <QtGlobal>

namespace Qqk::Core
{
SessionProfile defaultSessionProfile()
{
    SessionProfile profile;

    QString program = qEnvironmentVariable("SHELL");
    if (program.isEmpty()) {
        program = QFileInfo::exists(QStringLiteral("/bin/bash")) ? QStringLiteral("/bin/bash") : QStringLiteral("/bin/sh");
    }

    profile.program = program;
    profile.workingDirectory = QDir::homePath();
    profile.environment = {
        QStringLiteral("TERM=xterm-256color"),
        QStringLiteral("COLORTERM=truecolor"),
    };
    profile.initialSize = QSize(80, 24);
    return profile;
}
} // namespace Qqk::Core
