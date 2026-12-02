// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/workspace.h"

#include "core/ids.h"
#include "core/pane.h"

namespace Qqk::Core
{
Workspace::Workspace(QObject *parent) : QObject(parent)
{ }

Workspace::~Workspace()
{
    stop();
}

bool Workspace::start(const SessionProfile &profile, QString *error)
{
    if (m_pane) {
        if (error) {
            *error = QStringLiteral("workspace is already started");
        }
        return false;
    }

    m_tabId = makeUlid();
    m_layoutId = makeUlid();
    m_pane = new Pane(1, this);

    connect(m_pane, &Pane::output, this, &Workspace::output);
    connect(m_pane, &Pane::resized, this, [this](quint32 paneId, const QSize &size) {
        ++m_revision;
        Q_EMIT paneResized(paneId, size, m_revision);
    });
    connect(m_pane, &Pane::exited, this, &Workspace::paneExited);

    if (!m_pane->start(profile, error)) {
        m_pane->deleteLater();
        m_pane = nullptr;
        return false;
    }

    m_revision = 1;
    return true;
}

void Workspace::stop()
{
    if (m_pane) {
        m_pane->stop();
        m_pane->deleteLater();
        m_pane = nullptr;
    }
}

void Workspace::write(const QByteArray &data)
{
    if (m_pane) {
        m_pane->write(data);
    }
}

void Workspace::resize(const QSize &size)
{
    if (m_pane) {
        m_pane->resize(size);
    }
}

QByteArray Workspace::snapshot() const
{
    return m_pane ? m_pane->snapshot() : QByteArray();
}

QJsonObject Workspace::stateJson() const
{
    QJsonObject state;
    state.insert(QStringLiteral("workspace"), workspaceJson());
    state.insert(QStringLiteral("panes"), panesJson());
    return state;
}

QJsonObject Workspace::workspaceJson() const
{
    QJsonArray tabs;

    if (m_pane) {
        QJsonObject layout;
        layout.insert(QStringLiteral("id"), m_layoutId);
        layout.insert(QStringLiteral("type"), QStringLiteral("leaf"));
        layout.insert(QStringLiteral("pane"), static_cast<int>(m_pane->id()));

        QString title = m_pane->title();
        if (!m_pane->cwd().isEmpty()) {
            title = QStringLiteral("%1 — %2").arg(title, m_pane->cwd());
        }

        QJsonObject tab;
        tab.insert(QStringLiteral("id"), m_tabId);
        tab.insert(QStringLiteral("title_override"), QJsonValue::Null);
        tab.insert(QStringLiteral("title_auto"), title);
        tab.insert(QStringLiteral("active_pane"), static_cast<int>(m_pane->id()));
        tab.insert(QStringLiteral("layout"), layout);
        tabs.append(tab);
    }

    QJsonObject workspace;
    workspace.insert(QStringLiteral("id"), m_id);
    workspace.insert(QStringLiteral("name"), m_name);
    workspace.insert(QStringLiteral("revision"), static_cast<qint64>(m_revision));
    workspace.insert(QStringLiteral("active_tab"), m_pane ? QJsonValue(m_tabId) : QJsonValue(QJsonValue::Null));
    workspace.insert(QStringLiteral("tabs"), tabs);
    return workspace;
}

QJsonArray Workspace::panesJson() const
{
    QJsonArray panes;
    if (m_pane) {
        panes.append(m_pane->metadataJson(m_tabId));
    }
    return panes;
}

quint64 Workspace::revision() const
{
    return m_revision;
}

QSize Workspace::size() const
{
    return m_pane ? m_pane->size() : QSize();
}

quint32 Workspace::paneId() const
{
    return m_pane ? m_pane->id() : 0;
}

QString Workspace::paneTitle() const
{
    return m_pane ? m_pane->title() : QString();
}

QString Workspace::paneCwd() const
{
    return m_pane ? m_pane->cwd() : QString();
}

int Workspace::panePid() const
{
    return m_pane ? m_pane->pid() : 0;
}

bool Workspace::isRunning() const
{
    return m_pane && m_pane->isRunning();
}

QString Workspace::tabId() const
{
    return m_tabId;
}

QString Workspace::layoutId() const
{
    return m_layoutId;
}
} // namespace Qqk::Core
