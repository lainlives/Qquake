// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/workspace.h"

#include "core/ids.h"
#include "core/pane.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace Qqk::Core
{
namespace
{
QList<quint32> leafPaneIds(const LayoutNode *node)
{
    QList<quint32> ids;
    if (!node) {
        return ids;
    }
    if (node->type == LayoutNode::Type::Leaf) {
        ids.append(node->paneId);
        return ids;
    }
    ids.append(leafPaneIds(node->first.get()));
    ids.append(leafPaneIds(node->second.get()));
    return ids;
}
} // namespace

Workspace::Workspace(QObject *parent) : QObject(parent)
{ }

Workspace::~Workspace()
{
    stop();
}

bool Workspace::start(const SessionProfile &profile, QString *error)
{
    if (!m_tabs.isEmpty()) {
        if (error) {
            *error = QStringLiteral("workspace is already started");
        }
        return false;
    }

    const NewTabResult result = newTab(profile, QString(), true, error);
    return result.paneId != 0;
}

Workspace::NewTabResult Workspace::newTab(const SessionProfile &profile, const QString &title, bool activate, QString *error)
{
    Pane *pane = createPane(profile, error);
    if (!pane) {
        return {};
    }

    Tab tab;
    tab.id = makeUlid();
    tab.titleOverride = title;
    tab.activePane = pane->id();
    tab.layout = makeLeaf(pane->id());
    m_tabs.append(tab);
    m_panes.insert(pane->id(), pane);

    if (activate || m_activeTab.isEmpty()) {
        m_activeTab = tab.id;
        m_activePane = tab.activePane;
    }

    ++m_revision;
    applyLayoutSizes(false);
    Q_EMIT stateChanged();
    Q_EMIT paneCreated(tab.activePane);
    publishPane(tab.activePane);
    if (m_activeTab == tab.id) {
        Q_EMIT activeChanged(m_activeTab, m_activePane, m_revision);
    }

    return {tab.id, tab.activePane, m_revision};
}

Workspace::NewPaneResult Workspace::newPane(
    const QString &tabId, quint32 targetPaneId, Qt::Orientation orientation, double ratio, const SessionProfile &profile, QString *error)
{
    Tab *tab = findTab(tabId);
    if (!tab) {
        if (error) {
            *error = QStringLiteral("unknown tab: %1").arg(tabId);
        }
        return {};
    }

    LayoutNode *target = findLeaf(tab->layout.get(), targetPaneId);
    if (!target) {
        if (error) {
            *error = QStringLiteral("unknown pane: %1").arg(targetPaneId);
        }
        return {};
    }

    Pane *pane = createPane(profile, error);
    if (!pane) {
        return {};
    }

    const std::shared_ptr<LayoutNode> split = makeSplit(target, pane->id(), orientation, ratio);
    if (tab->layout.get() == target) {
        tab->layout = split;
    } else {
        LayoutNode *parent = findParent(tab->layout.get(), target);
        if (!parent) {
            pane->stop();
            pane->deleteLater();
            if (error) {
                *error = QStringLiteral("invalid layout tree");
            }
            return {};
        }
        if (parent->first.get() == target) {
            parent->first = split;
        } else {
            parent->second = split;
        }
    }

    m_panes.insert(pane->id(), pane);
    tab->activePane = pane->id();
    m_activeTab = tab->id;
    m_activePane = pane->id();

    ++m_revision;
    const QList<QPair<quint32, QSize>> changes = applyLayoutSizes(false);
    Q_EMIT stateChanged();
    Q_EMIT paneCreated(pane->id());
    publishPane(pane->id());
    Q_EMIT activeChanged(m_activeTab, m_activePane, m_revision);
    emitResizeSignals(changes);

    return {pane->id(), split->id, m_revision};
}

bool Workspace::closeTab(const QString &tabId, QString *error)
{
    Tab *tab = findTab(tabId);
    if (!tab) {
        if (error) {
            *error = QStringLiteral("unknown tab: %1").arg(tabId);
        }
        return false;
    }

    const QList<quint32> panes = leafPaneIds(tab->layout.get());
    const bool wasActive = (m_activeTab == tabId);
    for (quint32 paneId : panes) {
        removePane(paneId);
    }

    for (int index = 0; index < m_tabs.size(); ++index) {
        if (m_tabs.at(index).id == tabId) {
            m_tabs.removeAt(index);
            break;
        }
    }

    if (wasActive) {
        if (m_tabs.isEmpty()) {
            m_activeTab.clear();
            m_activePane = 0;
        } else {
            m_activeTab = m_tabs.first().id;
            m_activePane = m_tabs.first().activePane;
        }
    }

    ++m_revision;
    Q_EMIT stateChanged();
    Q_EMIT activeChanged(m_activeTab, m_activePane, m_revision);
    return true;
}

bool Workspace::closePane(quint32 paneId, QString *error)
{
    Tab *tab = tabForPane(paneId);
    if (!tab) {
        if (error) {
            *error = QStringLiteral("unknown pane: %1").arg(paneId);
        }
        return false;
    }

    if (paneCount(tab->layout.get()) <= 1) {
        return closeTab(tab->id, error);
    }

    LayoutNode *leaf = findLeaf(tab->layout.get(), paneId);
    if (!leaf) {
        if (error) {
            *error = QStringLiteral("invalid pane tree");
        }
        return false;
    }

    LayoutNode *parent = findParent(tab->layout.get(), leaf);
    if (!parent) {
        if (error) {
            *error = QStringLiteral("cannot remove root pane");
        }
        return false;
    }

    std::shared_ptr<LayoutNode> sibling = (parent->first.get() == leaf) ? parent->second : parent->first;
    LayoutNode *grandparent = findParent(tab->layout.get(), parent);
    if (grandparent) {
        if (grandparent->first.get() == parent) {
            grandparent->first = sibling;
        } else {
            grandparent->second = sibling;
        }
    } else {
        tab->layout = sibling;
    }

    removePane(paneId);
    const QList<quint32> remaining = leafPaneIds(tab->layout.get());
    if (tab->activePane == paneId) {
        tab->activePane = remaining.isEmpty() ? 0 : remaining.first();
    }
    if (m_activePane == paneId) {
        m_activePane = tab->activePane;
    }

    ++m_revision;
    const QList<QPair<quint32, QSize>> changes = applyLayoutSizes(false);
    Q_EMIT stateChanged();
    Q_EMIT activeChanged(m_activeTab, m_activePane, m_revision);
    emitResizeSignals(changes);
    return true;
}

bool Workspace::renameTab(const QString &tabId, const QString &title, QString *error)
{
    Tab *tab = findTab(tabId);
    if (!tab) {
        if (error) {
            *error = QStringLiteral("unknown tab: %1").arg(tabId);
        }
        return false;
    }
    tab->titleOverride = title;
    ++m_revision;
    Q_EMIT stateChanged();
    return true;
}

bool Workspace::moveTab(const QString &tabId, int index, QString *error)
{
    Tab *tab = findTab(tabId);
    if (!tab) {
        if (error) {
            *error = QStringLiteral("unknown tab: %1").arg(tabId);
        }
        return false;
    }

    const Tab copy = *tab;
    for (int current = 0; current < m_tabs.size(); ++current) {
        if (m_tabs.at(current).id == tabId) {
            m_tabs.removeAt(current);
            break;
        }
    }
    m_tabs.insert(std::clamp(index, 0, static_cast<int>(m_tabs.size())), copy);

    ++m_revision;
    Q_EMIT stateChanged();
    return true;
}

bool Workspace::activateTab(const QString &tabId, QString *error)
{
    Tab *tab = findTab(tabId);
    if (!tab) {
        if (error) {
            *error = QStringLiteral("unknown tab: %1").arg(tabId);
        }
        return false;
    }

    m_activeTab = tab->id;
    m_activePane = tab->activePane;
    ++m_revision;
    Q_EMIT activeChanged(m_activeTab, m_activePane, m_revision);
    return true;
}

bool Workspace::focusPane(quint32 paneId, QString *error)
{
    Tab *tab = tabForPane(paneId);
    if (!tab) {
        if (error) {
            *error = QStringLiteral("unknown pane: %1").arg(paneId);
        }
        return false;
    }

    tab->activePane = paneId;
    m_activeTab = tab->id;
    m_activePane = paneId;
    ++m_revision;
    Q_EMIT activeChanged(m_activeTab, m_activePane, m_revision);
    return true;
}

bool Workspace::resizeSplit(const QString &nodeId, double ratio, QString *error)
{
    for (Tab &tab : m_tabs) {
        std::function<LayoutNode *(LayoutNode *)> findNode = [&](LayoutNode *node) -> LayoutNode * {
            if (!node) {
                return nullptr;
            }
            if (node->id == nodeId) {
                return node;
            }
            if (LayoutNode *found = findNode(node->first.get())) {
                return found;
            }
            return findNode(node->second.get());
        };
        LayoutNode *node = findNode(tab.layout.get());
        if (!node) {
            continue;
        }
        if (node->type != LayoutNode::Type::Split) {
            if (error) {
                *error = QStringLiteral("node is not a split: %1").arg(nodeId);
            }
            return false;
        }
        node->ratio = std::clamp(ratio, 0.05, 0.95);
        ++m_revision;
        const QList<QPair<quint32, QSize>> changes = applyLayoutSizes(false);
        Q_EMIT stateChanged();
        emitResizeSignals(changes);
        return true;
    }

    if (error) {
        *error = QStringLiteral("unknown layout node: %1").arg(nodeId);
    }
    return false;
}

bool Workspace::resize(const QSize &size)
{
    const QSize bounded(std::clamp(size.width(), 2, 1000), std::clamp(size.height(), 2, 1000));
    if (bounded == m_size) {
        return false;
    }

    m_size = bounded;
    ++m_revision;
    const QList<QPair<quint32, QSize>> changes = applyLayoutSizes(false);
    emitResizeSignals(changes);
    return !changes.isEmpty();
}

bool Workspace::write(quint32 paneId, const QByteArray &data)
{
    Pane *pane = m_panes.value(paneId, nullptr);
    if (!pane) {
        return false;
    }
    pane->write(data);
    return true;
}

void Workspace::stop()
{
    const QList<Pane *> panes = m_panes.values();
    m_panes.clear();
    m_publishedPanes.clear();
    m_pendingOutput.clear();
    m_tabs.clear();
    m_activeTab.clear();
    m_activePane = 0;
    for (Pane *pane : panes) {
        pane->stop();
        pane->deleteLater();
    }
}

QByteArray Workspace::snapshot(quint32 paneId) const
{
    Pane *pane = m_panes.value(paneId, nullptr);
    return pane ? pane->snapshot()
                : QByteArray("\x1b"
                             "c");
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
    for (const Tab &tab : m_tabs) {
        QJsonObject tabObject;
        tabObject.insert(QStringLiteral("id"), tab.id);
        tabObject.insert(QStringLiteral("title_override"),
                         tab.titleOverride.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(tab.titleOverride));
        tabObject.insert(QStringLiteral("title_auto"), tabTitleAuto(tab));
        tabObject.insert(QStringLiteral("active_pane"), static_cast<int>(tab.activePane));
        tabObject.insert(QStringLiteral("layout"), layoutJson(tab.layout));
        tabs.append(tabObject);
    }

    QJsonObject workspace;
    workspace.insert(QStringLiteral("id"), QStringLiteral("main"));
    workspace.insert(QStringLiteral("name"), QStringLiteral("main"));
    workspace.insert(QStringLiteral("revision"), static_cast<qint64>(m_revision));
    workspace.insert(QStringLiteral("active_tab"), m_activeTab.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(m_activeTab));
    workspace.insert(QStringLiteral("tabs"), tabs);
    workspace.insert(QStringLiteral("size"),
                     QJsonObject {{QStringLiteral("cols"), m_size.width()}, {QStringLiteral("rows"), m_size.height()}});
    return workspace;
}

QJsonArray Workspace::panesJson() const
{
    QJsonArray panes;
    for (const Tab &tab : m_tabs) {
        const QList<quint32> ids = leafPaneIds(tab.layout.get());
        for (quint32 paneId : ids) {
            Pane *pane = m_panes.value(paneId, nullptr);
            if (pane) {
                panes.append(pane->metadataJson(tab.id));
            }
        }
    }
    return panes;
}

QList<quint32> Workspace::paneIds() const
{
    QList<quint32> ids;
    for (const Tab &tab : m_tabs) {
        ids.append(leafPaneIds(tab.layout.get()));
    }
    return ids;
}

QSize Workspace::paneSize(quint32 paneId) const
{
    Pane *pane = m_panes.value(paneId, nullptr);
    return pane ? pane->size() : QSize();
}

int Workspace::paneHistoryLimit(quint32 paneId) const
{
    Q_UNUSED(paneId)
    return Pane::DefaultHistoryLimit;
}

QString Workspace::tabIdForPane(quint32 paneId) const
{
    const Tab *tab = tabForPane(paneId);
    return tab ? tab->id : QString();
}

QString Workspace::activeTabId() const
{
    return m_activeTab;
}

quint32 Workspace::activePaneId() const
{
    return m_activePane;
}

quint64 Workspace::revision() const
{
    return m_revision;
}

QSize Workspace::size() const
{
    return m_size;
}

QString Workspace::tabId() const
{
    return m_activeTab;
}

QString Workspace::layoutId() const
{
    const Tab *tab = findTab(m_activeTab);
    return (tab && tab->layout) ? tab->layout->id : QString();
}

quint32 Workspace::paneId() const
{
    return m_activePane;
}

Workspace::Tab *Workspace::findTab(const QString &tabId)
{
    for (Tab &tab : m_tabs) {
        if (tab.id == tabId) {
            return &tab;
        }
    }
    return nullptr;
}

const Workspace::Tab *Workspace::findTab(const QString &tabId) const
{
    for (const Tab &tab : m_tabs) {
        if (tab.id == tabId) {
            return &tab;
        }
    }
    return nullptr;
}

Workspace::Tab *Workspace::tabForPane(quint32 paneId)
{
    for (Tab &tab : m_tabs) {
        if (findLeaf(tab.layout.get(), paneId)) {
            return &tab;
        }
    }
    return nullptr;
}

const Workspace::Tab *Workspace::tabForPane(quint32 paneId) const
{
    for (const Tab &tab : m_tabs) {
        if (findLeaf(tab.layout.get(), paneId)) {
            return &tab;
        }
    }
    return nullptr;
}

Pane *Workspace::createPane(const SessionProfile &profile, QString *error)
{
    const quint32 paneId = m_nextPaneId++;
    auto *pane = new Pane(paneId, this);
    connect(pane, &Pane::output, this, [this](quint32 id, const QByteArray &data) {
        if (m_publishedPanes.contains(id)) {
            Q_EMIT output(id, data);
        } else {
            m_pendingOutput[id].append(data);
        }
    });
    connect(pane, &Pane::exited, this, &Workspace::paneExited);
    if (!pane->start(profile, error)) {
        pane->deleteLater();
        return nullptr;
    }
    if (m_tabs.isEmpty() && m_panes.isEmpty()) {
        m_size = pane->size();
    } else if (m_size != pane->size()) {
        pane->resize(m_size);
    }
    return pane;
}

void Workspace::removePane(quint32 paneId)
{
    Pane *pane = m_panes.take(paneId);
    m_publishedPanes.remove(paneId);
    m_pendingOutput.remove(paneId);
    if (pane) {
        pane->stop();
        pane->deleteLater();
    }
}

void Workspace::publishPane(quint32 paneId)
{
    m_publishedPanes.insert(paneId);
    const QByteArray pending = m_pendingOutput.take(paneId);
    if (!pending.isEmpty()) {
        Q_EMIT output(paneId, pending);
    }
}

QString Workspace::tabTitleAuto(const Tab &tab) const
{
    Pane *pane = m_panes.value(tab.activePane, nullptr);
    if (!pane) {
        const QList<quint32> ids = leafPaneIds(tab.layout.get());
        if (!ids.isEmpty()) {
            pane = m_panes.value(ids.first(), nullptr);
        }
    }
    if (!pane) {
        return QStringLiteral("shell");
    }
    if (pane->cwd().isEmpty()) {
        return pane->title();
    }
    return QStringLiteral("%1 — %2").arg(pane->title(), pane->cwd());
}

LayoutNode *Workspace::findLeaf(LayoutNode *node, quint32 paneId)
{
    if (!node) {
        return nullptr;
    }
    if (node->type == LayoutNode::Type::Leaf) {
        return node->paneId == paneId ? node : nullptr;
    }
    if (LayoutNode *found = findLeaf(node->first.get(), paneId)) {
        return found;
    }
    return findLeaf(node->second.get(), paneId);
}

const LayoutNode *Workspace::findLeaf(const LayoutNode *node, quint32 paneId)
{
    if (!node) {
        return nullptr;
    }
    if (node->type == LayoutNode::Type::Leaf) {
        return node->paneId == paneId ? node : nullptr;
    }
    if (const LayoutNode *found = findLeaf(node->first.get(), paneId)) {
        return found;
    }
    return findLeaf(node->second.get(), paneId);
}

LayoutNode *Workspace::findParent(LayoutNode *node, const LayoutNode *target)
{
    if (!node || node->type != LayoutNode::Type::Split) {
        return nullptr;
    }
    if (node->first.get() == target || node->second.get() == target) {
        return node;
    }
    if (LayoutNode *found = findParent(node->first.get(), target)) {
        return found;
    }
    return findParent(node->second.get(), target);
}

int Workspace::paneCount(const LayoutNode *node)
{
    if (!node) {
        return 0;
    }
    if (node->type == LayoutNode::Type::Leaf) {
        return 1;
    }
    return paneCount(node->first.get()) + paneCount(node->second.get());
}

void Workspace::collectPaneIds(const LayoutNode *node, QList<quint32> &ids)
{
    if (!node) {
        return;
    }
    if (node->type == LayoutNode::Type::Leaf) {
        ids.append(node->paneId);
        return;
    }
    collectPaneIds(node->first.get(), ids);
    collectPaneIds(node->second.get(), ids);
}

QJsonObject Workspace::layoutJson(const std::shared_ptr<LayoutNode> &node)
{
    if (!node) {
        return {};
    }
    if (node->type == LayoutNode::Type::Leaf) {
        return QJsonObject {{QStringLiteral("id"), node->id},
                            {QStringLiteral("type"), QStringLiteral("leaf")},
                            {QStringLiteral("pane"), static_cast<int>(node->paneId)}};
    }
    return QJsonObject {
        {QStringLiteral("id"), node->id},
        {QStringLiteral("type"), QStringLiteral("split")},
        {QStringLiteral("orientation"), node->orientation == Qt::Horizontal ? QStringLiteral("row") : QStringLiteral("column")},
        {QStringLiteral("ratio"), node->ratio},
        {QStringLiteral("first"), layoutJson(node->first)},
        {QStringLiteral("second"), layoutJson(node->second)}};
}

std::shared_ptr<LayoutNode> Workspace::makeLeaf(quint32 paneId)
{
    auto node = std::make_shared<LayoutNode>();
    node->type = LayoutNode::Type::Leaf;
    node->id = makeUlid();
    node->paneId = paneId;
    return node;
}

std::shared_ptr<LayoutNode> Workspace::makeSplit(LayoutNode *target, quint32 newPaneId, Qt::Orientation orientation, double ratio)
{
    auto split = std::make_shared<LayoutNode>();
    split->type = LayoutNode::Type::Split;
    split->id = makeUlid();
    split->orientation = orientation;
    split->ratio = std::clamp(ratio, 0.05, 0.95);

    auto firstLeaf = std::make_shared<LayoutNode>();
    firstLeaf->type = LayoutNode::Type::Leaf;
    firstLeaf->id = target->id;
    firstLeaf->paneId = target->paneId;
    split->first = firstLeaf;
    split->second = makeLeaf(newPaneId);
    return split;
}

void Workspace::computeSizes(const std::shared_ptr<LayoutNode> &node, const QSize &area, QHash<quint32, QSize> &sizes) const
{
    if (!node) {
        return;
    }
    if (node->type == LayoutNode::Type::Leaf) {
        sizes.insert(node->paneId, area);
        return;
    }

    if (node->orientation == Qt::Horizontal) {
        const int columns = area.width();
        const int first = std::clamp(static_cast<int>(std::floor(columns * node->ratio)), 2, std::max(2, columns - 2));
        const int second = std::max(2, columns - first);
        computeSizes(node->first, QSize(first, area.height()), sizes);
        computeSizes(node->second, QSize(second, area.height()), sizes);
    } else {
        const int rows = area.height();
        const int first = std::clamp(static_cast<int>(std::floor(rows * node->ratio)), 2, std::max(2, rows - 2));
        const int second = std::max(2, rows - first);
        computeSizes(node->first, QSize(area.width(), first), sizes);
        computeSizes(node->second, QSize(area.width(), second), sizes);
    }
}

QList<QPair<quint32, QSize>> Workspace::applyLayoutSizes(bool emitSignals)
{
    QList<QPair<quint32, QSize>> changes;
    for (const Tab &tab : m_tabs) {
        QHash<quint32, QSize> sizes;
        computeSizes(tab.layout, m_size, sizes);
        for (auto it = sizes.constBegin(); it != sizes.constEnd(); ++it) {
            Pane *pane = m_panes.value(it.key(), nullptr);
            if (pane && pane->resize(it.value())) {
                changes.append({it.key(), it.value()});
            }
        }
    }
    if (emitSignals) {
        emitResizeSignals(changes);
    }
    return changes;
}

void Workspace::emitResizeSignals(const QList<QPair<quint32, QSize>> &changes)
{
    for (const auto &change : changes) {
        Q_EMIT paneResized(change.first, change.second, m_revision);
    }
}
} // namespace Qqk::Core
