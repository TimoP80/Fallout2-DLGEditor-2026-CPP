#pragma once

#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QMap>
#include <QPainterPath>
#include <QPointF>
#include <QSharedPointer>
#include <QString>
#include <QStringList>
#include <QVector>

#include "core/model/node.h"

class QGraphicsPathItem;
class QGraphicsSceneMouseEvent;

namespace Fallout2 {

class DialogueModel;

//! \brief Graphics scene for the dialogue node-based editor
/*!
 * Draws dialogue nodes and their connections, supports selecting and
 * dragging nodes, and creates connections by dragging from a node's
 * output port to another node.
 */
class DialogueScene : public QGraphicsScene
{
    Q_OBJECT

public:
    explicit DialogueScene(QObject* parent = nullptr);
    ~DialogueScene() override;

    //! Set the dialogue model to visualize and interact with
    void setModel(DialogueModel* model);

    //! Get the model used by the scene
    DialogueModel* model() const { return m_model; }

    //! Rebuild all node and connection views from the model
    void refresh();

    //! Repaint one node and the connections that touch it
    void refreshNode(const QString& nodeId);

    //! Add the view for a node that is already in the model
    void addNodeView(QSharedPointer<Node> node);

    //! Remove the view of a node and its connections
    void removeNodeView(const QString& nodeId);

    //! Draw a connection between two nodes
    void connectNodesView(const QString& fromId, const QString& toId);

    //! Remove the view of a connection between two nodes
    void disconnectNodesView(const QString& fromId, const QString& toId);

    //! Add or remove connection views so they match the model for one node
    void syncConnectionsFor(const QString& nodeId);

    //! Select exactly one node (clears other selections)
    void selectNode(const QString& nodeId);

    //! Ask the view to center on a node
    void centerOnNode(const QString& nodeId);

    //! The single selected node, or nullptr
    QSharedPointer<Node> selectedNode() const;

    //! IDs of all selected nodes
    QStringList selectedNodeIds() const;

    //! Position for a new node that does not overlap the existing ones
    QPointF nextNodePosition() const;

signals:
    //! Emitted when a single node is selected
    void nodeSelected(QSharedPointer<Node> node);

    //! Emitted when the selection changes (may contain several IDs)
    void selectionChanged(const QStringList& nodeIds);

    //! Emitted after the user moved a node
    void nodePositionChanged(const QString& nodeId, const QPointF& position);

    //! Emitted after a connection is created by the user
    void connectionCreated(const QString& fromId, const QString& toId);

    //! Emitted when the user double-clicks a node
    void nodeDoubleClicked(const QString& nodeId);

    //! Emitted when the graph changed through direct interaction
    void graphChanged();

    //! Emitted when the scene wants a view to center on a point
    void centerOnRequested(const QPointF& scenePos);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void drawBackground(QPainter* painter, const QRectF& rect) override;

private slots:
    void onSelectionChanged();

private:
    struct NodeView;
    struct ConnectionView;

    friend struct NodeView;
    friend struct ConnectionView;

    NodeView* nodeView(const QString& nodeId) const;
    NodeView* nodeViewAt(const QPointF& scenePos, bool* onOutputPort = nullptr) const;
    void updateConnectionsFor(const QString& nodeId);
    void updateAllConnections();
    void handleNodeMoved(NodeView* view);

    DialogueModel* m_model{nullptr};
    QMap<QString, NodeView*> m_nodeViews;
    QVector<ConnectionView*> m_connections;
    QString m_connectingFrom;
    QGraphicsPathItem* m_tempConnection{nullptr};
};

//! \brief Visual representation of a dialogue node
struct DialogueScene::NodeView : public QGraphicsItem
{
    NodeView(DialogueScene* scene, QSharedPointer<Node> node);

    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

    QString nodeId() const;
    QPointF outputPortScenePos() const;
    QPointF inputPortScenePos() const;

    //! Height of the box: it grows with the number of player options
    qreal nodeHeight() const;

    //! Tell the scene that the box size changed, then repaint
    void refreshGeometry();

    static constexpr qreal Width = 240.0;
    static constexpr qreal Height = 130.0;         //!< Height without options
    static constexpr qreal OptionRowHeight = 17.0; //!< One player option line

    DialogueScene* m_scene{nullptr};
    QSharedPointer<Node> m_node;
};

//! \brief Visual representation of a connection between two nodes
struct DialogueScene::ConnectionView : public QGraphicsItem
{
    ConnectionView(DialogueScene* scene, const QString& fromId, const QString& toId);

    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

    //! Recompute the curve from the current node positions
    void updateGeometry();

    QString fromId() const { return m_fromId; }
    QString toId() const { return m_toId; }

    DialogueScene* m_scene{nullptr};
    QString m_fromId;
    QString m_toId;
    QPainterPath m_path;
    QRectF m_bounds;
    QPointF m_p1;
    QPointF m_p2;
    QPointF m_c2;
};

} // namespace Fallout2
