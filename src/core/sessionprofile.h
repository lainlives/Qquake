// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QSize>
#include <QString>
#include <QStringList>

namespace Qqk::Core
{
/** Server-side settings needed to start one terminal process. */
struct SessionProfile {
    QString name = QStringLiteral("default");
    QString program;
    QStringList arguments;
    QString workingDirectory;
    QStringList environment;
    QSize initialSize {80, 24};
};

/** Returns the profile used when no profile has been configured yet. */
SessionProfile defaultSessionProfile();
} // namespace Qqk::Core
