// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QApplication>
#include <QStringList>

namespace Qqk::Ui
{
/** Runs the desktop GUI entry point. Returns the process exit code. */
int run(QApplication &app, const QStringList &arguments);
} // namespace Qqk::Ui
