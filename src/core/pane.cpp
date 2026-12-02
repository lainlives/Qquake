// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/pane.h"

#include "Pty.h"
#include "core/terminalmodel.h"

#include <QFileInfo>
#include <QProcess>

#include <algorithm>

namespace Qqk::Core
{
Pane::Pane(quint32 id, QObject *parent) : QObject(parent), m_id(id)
{ }

Pane::~Pane()
{
    stop();
}

bool Pane::start(const SessionProfile &profile, QString *error)
{
    if (m_pty) {
        if (error) {
            *error = QStringLiteral("pane is already started");
        }
        return false;
    }

    m_profileName = profile.name;
    m_cwd = profile.workingDirectory;
    m_size = profile.initialSize;
    m_title = QFileInfo(profile.program).fileName();
    if (m_title.isEmpty()) {
        m_title = profile.name;
    }

    m_model = std::make_unique<TerminalModel>();
    if (!m_model->reset(m_size.width(), m_size.height(), DefaultHistoryLimit, error)) {
        m_model.reset();
        return false;
    }

    m_pty = new Konsole::Pty(this);
    connect(m_pty, &Konsole::Pty::receivedData, this, [this](const char *data, int length) {
        const QByteArray chunk(data, length);
        if (m_model) {
            m_model->receive(chunk);
        }
        Q_EMIT output(m_id, chunk);
    });
    connect(
        m_pty, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this](int, QProcess::ExitStatus) { Q_EMIT exited(m_id); });

    m_pty->setInitialWorkingDirectory(profile.workingDirectory);
    m_pty->setWindowSize(profile.initialSize.width(), profile.initialSize.height(), 0, 0);

    if (m_pty->start(profile.program, profile.arguments, profile.environment) != 0) {
        if (error) {
            *error = QStringLiteral("failed to start %1: %2").arg(profile.program, m_pty->errorString());
        }
        m_pty->deleteLater();
        m_pty = nullptr;
        m_model.reset();
        return false;
    }

    m_pid = static_cast<int>(m_pty->processId());
    return true;
}

void Pane::stop()
{
    if (!m_pty) {
        return;
    }

    // Closing the master sends SIGHUP to the foreground process group, which
    // is the normal terminal hangup path and is faster than a generic
    // terminate() with an interactive shell.
    m_pty->closePty();
    if (!m_pty->waitForFinished(1000)) {
        m_pty->terminate();
        if (!m_pty->waitForFinished(1000)) {
            m_pty->kill();
            m_pty->waitForFinished(1000);
        }
    }
    m_pty->deleteLater();
    m_pty = nullptr;
    m_pid = 0;
    m_model.reset();
}

void Pane::write(const QByteArray &data)
{
    if (m_pty && isRunning()) {
        m_pty->sendData(data);
    }
}

void Pane::resize(const QSize &size)
{
    const QSize bounded(std::clamp(size.width(), 2, 1000), std::clamp(size.height(), 2, 1000));
    if (bounded == m_size) {
        return;
    }

    m_size = bounded;
    if (m_pty) {
        m_pty->setWindowSize(m_size.width(), m_size.height(), 0, 0);
    }
    if (m_model) {
        m_model->setSize(m_size.width(), m_size.height());
    }
    Q_EMIT resized(m_id, m_size);
}

QByteArray Pane::snapshot() const
{
    return m_model ? m_model->canonicalSnapshot()
                   : QByteArray("\x1b"
                                "c");
}

QJsonObject Pane::metadataJson(const QString &tabId) const
{
    QJsonObject sizeObject;
    sizeObject.insert(QStringLiteral("cols"), m_size.width());
    sizeObject.insert(QStringLiteral("rows"), m_size.height());

    QJsonObject pane;
    pane.insert(QStringLiteral("id"), static_cast<int>(m_id));
    pane.insert(QStringLiteral("tab"), tabId);
    pane.insert(QStringLiteral("profile"), m_profileName);
    pane.insert(QStringLiteral("title"), m_title);
    pane.insert(QStringLiteral("cwd"), m_cwd);
    pane.insert(QStringLiteral("pid"), m_pid);
    pane.insert(QStringLiteral("size"), sizeObject);
    pane.insert(QStringLiteral("history_limit"), DefaultHistoryLimit);
    pane.insert(QStringLiteral("activity"), QStringLiteral("idle"));
    pane.insert(QStringLiteral("bell"), false);
    return pane;
}

quint32 Pane::id() const
{
    return m_id;
}

QString Pane::title() const
{
    return m_title;
}

QString Pane::cwd() const
{
    return m_cwd;
}

int Pane::pid() const
{
    return m_pid;
}

QSize Pane::size() const
{
    return m_size;
}

bool Pane::isRunning() const
{
    return m_pty && m_pty->state() != QProcess::NotRunning;
}
} // namespace Qqk::Core
