// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "core/sessionprofile.h"

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QSize>
#include <QString>
#include <QVector>
#include <Qt>

#include <memory>

namespace Qqk::Core
{
class Pane;

/** One node of a tab's split tree. */
struct LayoutNode {
    enum class Type { Leaf, Split };

    Type type = Type::Leaf;
    QString id;
    quint32 paneId = 0;
    Qt::Orientation orientation = Qt::Horizontal;
    double ratio = 0.5;
    std::shared_ptr<LayoutNode> first;
    std::shared_ptr<LayoutNode> second;
};

/**
 * The shared workspace model: tabs, pane layout trees, and the revision/
 * active-state bookkeeping used by the protocol.
 */
class Workspace : public QObject
{
    Q_OBJECT

public:
    struct NewTabResult {
        QString tabId;
        quint32 paneId = 0;
        quint64 revision = 0;
    };

    struct NewPaneResult {
        quint32 paneId = 0;
        QString nodeId;
        quint64 revision = 0;
    };

    explicit Workspace(QObject *parent = nullptr);
    ~Workspace() override;

    bool start(const SessionProfile &profile, QString *error = nullptr);
    NewTabResult newTab(const SessionProfile &profile, const QString &title, bool activate, QString *error = nullptr);
    NewPaneResult newPane(const QString &tabId,
                          quint32 targetPaneId,
                          Qt::Orientation orientation,
                          double ratio,
                          const SessionProfile &profile,
                          QString *error = nullptr);
    bool closeTab(const QString &tabId, QString *error = nullptr);
    bool closePane(quint32 paneId, QString *error = nullptr);
    bool renameTab(const QString &tabId, const QString &title, QString *error = nullptr);
    bool moveTab(const QString &tabId, int index, QString *error = nullptr);
    bool activateTab(const QString &tabId, QString *error = nullptr);
    bool focusPane(quint32 paneId, QString *error = nullptr);
    bool resizeSplit(const QString &nodeId, double ratio, QString *error = nullptr);

    bool resize(const QSize &size);
    bool write(quint32 paneId, const QByteArray &data);

    void stop();

    QByteArray snapshot(quint32 paneId) const;
    QJsonObject stateJson() const;
    QJsonObject workspaceJson() const;
    QJsonArray panesJson() const;

    QList<quint32> paneIds() const;
    QSize paneSize(quint32 paneId) const;
    int paneHistoryLimit(quint32 paneId) const;
    QString tabIdForPane(quint32 paneId) const;
    QString activeTabId() const;
    quint32 activePaneId() const;

    quint64 revision() const;
    QSize size() const;
    QString tabId() const;
    QString layoutId() const;
    quint32 paneId() const;

Q_SIGNALS:
    void output(quint32 paneId, const QByteArray &data);
    void paneResized(quint32 paneId, const QSize &size, quint64 revision);
    void paneCreated(quint32 paneId);
    void paneExited(quint32 paneId);
    void stateChanged();
    void activeChanged(const QString &tabId, quint32 paneId, quint64 revision);

private:
    struct Tab {
        QString id;
        QString titleOverride;
        quint32 activePane = 0;
        std::shared_ptr<LayoutNode> layout;
    };

    Tab *findTab(const QString &tabId);
    const Tab *findTab(const QString &tabId) const;
    Tab *tabForPane(quint32 paneId);
    const Tab *tabForPane(quint32 paneId) const;

    Pane *createPane(const SessionProfile &profile, QString *error);
    void removePane(quint32 paneId);
    void publishPane(quint32 paneId);
    QString tabTitleAuto(const Tab &tab) const;

    static LayoutNode *findLeaf(LayoutNode *node, quint32 paneId);
    static const LayoutNode *findLeaf(const LayoutNode *node, quint32 paneId);
    static LayoutNode *findParent(LayoutNode *node, const LayoutNode *target);
    static int paneCount(const LayoutNode *node);
    static void collectPaneIds(const LayoutNode *node, QList<quint32> &ids);
    static QJsonObject layoutJson(const std::shared_ptr<LayoutNode> &node);
    static std::shared_ptr<LayoutNode> makeLeaf(quint32 paneId);
    static std::shared_ptr<LayoutNode> makeSplit(LayoutNode *target, quint32 newPaneId, Qt::Orientation orientation, double ratio);

    void computeSizes(const std::shared_ptr<LayoutNode> &node, const QSize &area, QHash<quint32, QSize> &sizes) const;
    QList<QPair<quint32, QSize>> applyLayoutSizes(bool emitSignals);
    void emitResizeSignals(const QList<QPair<quint32, QSize>> &changes);

    QVector<Tab> m_tabs;
    QHash<quint32, Pane *> m_panes;
    QSet<quint32> m_publishedPanes;
    QHash<quint32, QByteArray> m_pendingOutput;
    QString m_activeTab;
    quint32 m_activePane = 0;
    quint32 m_nextPaneId = 1;
    quint64 m_revision = 1;
    QSize m_size {80, 24};
};
} // namespace Qqk::Core
