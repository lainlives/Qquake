// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "core/sessionprofile.h"

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QSize>
#include <QString>

#include <memory>

namespace Konsole
{
class Pty;
}

namespace Qqk::Core
{
class TerminalModel;

/**
 * One terminal process plus the headless screen/history model used for
 * canonical snapshots.
 */
class Pane : public QObject
{
    Q_OBJECT

public:
    static constexpr int DefaultHistoryLimit = 10000;

    explicit Pane(quint32 id, QObject *parent = nullptr);
    ~Pane() override;

    bool start(const SessionProfile &profile, QString *error = nullptr);
    void stop();

    void write(const QByteArray &data);
    void resize(const QSize &size);

    QByteArray snapshot() const;
    QJsonObject metadataJson(const QString &tabId) const;

    quint32 id() const;
    QString title() const;
    QString cwd() const;
    int pid() const;
    QSize size() const;
    bool isRunning() const;

Q_SIGNALS:
    void output(quint32 paneId, const QByteArray &data);
    void resized(quint32 paneId, const QSize &size);
    void exited(quint32 paneId);

private:
    void appendOutput(const QByteArray &data);

    quint32 m_id;
    QString m_profileName = QStringLiteral("default");
    QString m_title;
    QString m_cwd;
    QSize m_size {80, 24};
    int m_pid = 0;
    Konsole::Pty *m_pty = nullptr;
    std::unique_ptr<TerminalModel> m_model;
};
} // namespace Qqk::Core
