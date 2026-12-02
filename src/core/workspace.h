// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "core/sessionprofile.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QSize>
#include <QString>

namespace Qqk::Core
{
class Pane;

/**
 * The v1 workspace: one tab with one pane.
 *
 * The model already carries stable tab/layout IDs so a later multi-pane
 * implementation does not need to change the JSON shape.
 */
class Workspace : public QObject
{
    Q_OBJECT

public:
    explicit Workspace(QObject *parent = nullptr);
    ~Workspace() override;

    bool start(const SessionProfile &profile, QString *error = nullptr);
    void stop();

    void write(const QByteArray &data);
    void resize(const QSize &size);

    QByteArray snapshot() const;
    QJsonObject stateJson() const;
    QJsonObject workspaceJson() const;
    QJsonArray panesJson() const;

    quint64 revision() const;
    QSize size() const;
    quint32 paneId() const;
    QString paneTitle() const;
    QString paneCwd() const;
    int panePid() const;
    bool isRunning() const;
    QString tabId() const;
    QString layoutId() const;

Q_SIGNALS:
    void output(quint32 paneId, const QByteArray &data);
    void paneResized(quint32 paneId, const QSize &size, quint64 revision);
    void paneExited(quint32 paneId);

private:
    Pane *m_pane = nullptr;
    QString m_id = QStringLiteral("main");
    QString m_name = QStringLiteral("main");
    QString m_tabId;
    QString m_layoutId;
    quint64 m_revision = 1;
};
} // namespace Qqk::Core
