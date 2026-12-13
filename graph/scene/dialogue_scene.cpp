#include "graph/scene/dialogue_scene.h"

#include <QFont>
#include <QGraphicsPathItem>
#include <QGraphicsSceneMouseEvent>
#include <QLineF>
#include <QPainter>
#include <QPainterPathStroker>
#include <QPen>
#include <QStyleOptionGraphicsItem>
#include <QtMath>

#include <algorithm>
#include <cmath>

#include "core/model/dialogue_model.h"

namespace Fallout2 {

//! \brief Constructor
DialogueScene::DialogueScene(QObject* parent)
    : QGraphicsScene(parent)
{
    setSceneRect(-2000, -2000, 4000, 4000);
    connect(this, &QGraphicsScene::selectionChanged, this, &DialogueScene::onSelectionChanged);
}

//! \brief Destructor
DialogueScene::~DialogueScene()
{
    // Items owned by the scene are deleted by QGraphicsScene, so only
    // clear the lookup tables here.
    m_nodeViews.clear();
    m_connections.clear();
}

void DialogueScene::setModel(DialogueModel* model)
{
    if (m_model == model) {
        return;
    }
    m_model = model;
    refresh();
}

void DialogueScene::refresh()
{
    // Remove connection views first: they reference node views.
    for (ConnectionView* conn : m_connections) {
        removeItem(conn);
        delete conn;
    }
    m_connections.clear();

    for (NodeView* view : m_nodeViews) {
        removeItem(view);
        delete view;
    }
    m_nodeViews.clear();

    if (!m_model) {
        update();
        return;
    }

    int index = 0;
    for (const QSharedPointer<Node>& node : m_model->allNodes()) {
        QPointF pos = node->position();
        if (pos.x() < 0 || pos.y() < 0) {
            pos = QPointF(60 + (index % 3) * 300, 60 + (index / 3) * 200);
            node->setPosition(pos);
        }
        addNodeView(node);
        ++index;
    }

    const auto& connections = m_model->outgoingConnections();
    for (auto it = connections.constBegin(); it != connections.constEnd(); ++it) {
        for (const QString& toId : it.value()) {
            connectNodesView(it.key(), toId);
        }
    }

    update();
}

void DialogueScene::refreshNode(const QString& nodeId)
{
    NodeView* view = nodeView(nodeId);
    if (view) {
        view->update();
    }
    updateConnectionsFor(nodeId);
}

void DialogueScene::addNodeView(QSharedPointer<Node> node)
{
    if (!node || m_nodeViews.contains(node->id())) {
        return;
    }

    QPointF pos = node->position();
    if (pos.x() < 0 || pos.y() < 0) {
        pos = nextNodePosition();
    }
    node->setPosition(pos);

    NodeView* view = new NodeView(this, node);
    view->setPos(pos);      // before addItem: no position-change signal
    view->setZValue(0);
    addItem(view);
    m_nodeViews.insert(node->id(), view);
}

void DialogueScene::removeNodeView(const QString& nodeId)
{
    NodeView* view = m_nodeViews.take(nodeId);
    if (!view) {
        return;
    }

    for (int i = m_connections.size() - 1; i >= 0; --i) {
        ConnectionView* conn = m_connections.at(i);
        if (conn->m_fromId == nodeId || conn->m_toId == nodeId) {
            removeItem(conn);
            delete conn;
            m_connections.removeAt(i);
        }
    }

    removeItem(view);
    delete view;
}

void DialogueScene::connectNodesView(const QString& fromId, const QString& toId)
{
    if (fromId == toId || !m_nodeViews.contains(fromId) || !m_nodeViews.contains(toId)) {
        return;
    }

    for (ConnectionView* conn : m_connections) {
        if (conn->m_fromId == fromId && conn->m_toId == toId) {
            return;
        }
    }

    ConnectionView* conn = new ConnectionView(this, fromId, toId);
    conn->setZValue(-1);
    addItem(conn);
    conn->updateGeometry();
    m_connections.append(conn);
}

void DialogueScene::disconnectNodesView(const QString& fromId, const QString& toId)
{
    for (int i = m_connections.size() - 1; i >= 0; --i) {
        ConnectionView* conn = m_connections.at(i);
        if (conn->m_fromId == fromId && conn->m_toId == toId) {
            removeItem(conn);
            delete conn;
            m_connections.removeAt(i);
        }
    }
}

void DialogueScene::syncConnectionsFor(const QString& nodeId)
{
    if (!m_model) {
        return;
    }

    const QStringList targets = m_model->outgoingConnections().value(nodeId);

    for (int i = m_connections.size() - 1; i >= 0; --i) {
        ConnectionView* conn = m_connections.at(i);
        if (conn->m_fromId == nodeId && !targets.contains(conn->m_toId)) {
            removeItem(conn);
            delete conn;
            m_connections.removeAt(i);
        }
    }

    for (const QString& toId : targets) {
        connectNodesView(nodeId, toId);
    }
}

void DialogueScene::selectNode(const QString& nodeId)
{
    if (!m_nodeViews.contains(nodeId)) {
        return;
    }
    clearSelection();
    m_nodeViews.value(nodeId)->setSelected(true);
}

void DialogueScene::centerOnNode(const QString& nodeId)
{
    NodeView* view = nodeView(nodeId);
    if (!view) {
        return;
    }
    emit centerOnRequested(view->sceneBoundingRect().center());
}

QSharedPointer<Node> DialogueScene::selectedNode() const
{
    for (auto it = m_nodeViews.constBegin(); it != m_nodeViews.constEnd(); ++it) {
        if (it.value()->isSelected()) {
            return it.value()->m_node;
        }
    }
    return nullptr;
}

QStringList DialogueScene::selectedNodeIds() const
{
    QStringList ids;
    for (auto it = m_nodeViews.constBegin(); it != m_nodeViews.constEnd(); ++it) {
        if (it.value()->isSelected()) {
            ids << it.key();
        }
    }
    return ids;
}

QPointF DialogueScene::nextNodePosition() const
{
    const int index = m_nodeViews.size();
    return QPointF(60 + (index % 3) * 300, 60 + (index / 3) * 200);
}

DialogueScene::NodeView* DialogueScene::nodeView(const QString& nodeId) const
{
    return m_nodeViews.value(nodeId, nullptr);
}

DialogueScene::NodeView* DialogueScene::nodeViewAt(const QPointF& scenePos, bool* onOutputPort) const
{
    if (onOutputPort) {
        *onOutputPort = false;
    }

    const QList<QGraphicsItem*> hitItems = items(scenePos);
    for (QGraphicsItem* item : hitItems) {
        NodeView* view = nullptr;
        for (auto it = m_nodeViews.constBegin(); it != m_nodeViews.constEnd(); ++it) {
            if (it.value() == item) {
                view = it.value();
                break;
            }
        }
        if (!view) {
            continue;
        }
        if (onOutputPort) {
            *onOutputPort = QLineF(scenePos, view->outputPortScenePos()).length() <= 16.0;
        }
        return view;
    }
    return nullptr;
}

void DialogueScene::updateConnectionsFor(const QString& nodeId)
{
    for (ConnectionView* conn : m_connections) {
        if (conn->m_fromId == nodeId || conn->m_toId == nodeId) {
            conn->updateGeometry();
        }
    }
}

void DialogueScene::updateAllConnections()
{
    for (ConnectionView* conn : m_connections) {
        conn->updateGeometry();
    }
}

void DialogueScene::handleNodeMoved(NodeView* view)
{
    if (!view || !view->m_node) {
        return;
    }
    view->m_node->setPosition(view->pos());
    updateConnectionsFor(view->m_node->id());
    emit nodePositionChanged(view->m_node->id(), view->pos());
}

void DialogueScene::onSelectionChanged()
{
    const QStringList ids = selectedNodeIds();
    emit selectionChanged(ids);
    if (ids.size() == 1 && m_model) {
        emit nodeSelected(m_model->node(ids.first()));
    }
}

void DialogueScene::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        bool onOutput = false;
        NodeView* view = nodeViewAt(event->scenePos(), &onOutput);
        if (view && onOutput) {
            m_connectingFrom = view->nodeId();
            m_tempConnection = new QGraphicsPathItem();
            m_tempConnection->setPen(QPen(QColor(0, 200, 120), 2.0, Qt::DashLine));
            m_tempConnection->setZValue(10);
            addItem(m_tempConnection);
            event->accept();
            return;
        }
    }
    QGraphicsScene::mousePressEvent(event);
}

void DialogueScene::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    if (!m_connectingFrom.isEmpty() && m_tempConnection) {
        NodeView* fromView = nodeView(m_connectingFrom);
        if (fromView) {
            const QPointF p1 = fromView->outputPortScenePos();
            const QPointF p2 = event->scenePos();
            const qreal dx = qMax(50.0, qAbs(p2.x() - p1.x()) * 0.5);
            QPainterPath path(p1);
            path.cubicTo(p1 + QPointF(dx, 0), p2 - QPointF(dx, 0), p2);
            m_tempConnection->setPath(path);
        }
        event->accept();
        return;
    }
    QGraphicsScene::mouseMoveEvent(event);
}

void DialogueScene::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    if (!m_connectingFrom.isEmpty()) {
        const QString fromId = m_connectingFrom;
        m_connectingFrom.clear();

        if (m_tempConnection) {
            removeItem(m_tempConnection);
            delete m_tempConnection;
            m_tempConnection = nullptr;
        }

        NodeView* target = nodeViewAt(event->scenePos());
        if (target && target->nodeId() != fromId) {
            const QString toId = target->nodeId();
            if (m_model && m_model->connectNodes(fromId, toId)) {
                connectNodesView(fromId, toId);
                emit connectionCreated(fromId, toId);
                emit graphChanged();
            }
        }
        event->accept();
        return;
    }
    QGraphicsScene::mouseReleaseEvent(event);
}

void DialogueScene::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    NodeView* view = nodeViewAt(event->scenePos());
    if (view) {
        emit nodeDoubleClicked(view->nodeId());
        event->accept();
        return;
    }
    QGraphicsScene::mouseDoubleClickEvent(event);
}

void DialogueScene::drawBackground(QPainter* painter, const QRectF& rect)
{
    painter->fillRect(rect, QColor(30, 30, 34));

    const qreal step = 40.0;
    const qreal left = std::floor(rect.left() / step) * step;
    const qreal top = std::floor(rect.top() / step) * step;
    painter->setPen(QPen(QColor(48, 48, 56), 1.0));
    for (qreal x = left; x < rect.right(); x += step) {
        for (qreal y = top; y < rect.bottom(); y += step) {
            painter->drawPoint(QPointF(x, y));
        }
    }
}

// ---------------------------------------------------------------------------
// NodeView
// ---------------------------------------------------------------------------

DialogueScene::NodeView::NodeView(DialogueScene* scene, QSharedPointer<Node> node)
    : m_scene(scene)
    , m_node(node)
{
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
}

QString DialogueScene::NodeView::nodeId() const
{
    return m_node ? m_node->id() : QString();
}

QRectF DialogueScene::NodeView::boundingRect() const
{
    const qreal pad = 7.0;
    return QRectF(-Width / 2 - pad, -Height / 2 - pad, Width + 2 * pad, Height + 2 * pad);
}

QPainterPath DialogueScene::NodeView::shape() const
{
    QPainterPath path;
    path.addRoundedRect(QRectF(-Width / 2, -Height / 2, Width, Height), 8, 8);
    return path;
}

QPointF DialogueScene::NodeView::outputPortScenePos() const
{
    return mapToScene(Width / 2, 0);
}

QPointF DialogueScene::NodeView::inputPortScenePos() const
{
    return mapToScene(-Width / 2, 0);
}

QVariant DialogueScene::NodeView::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionHasChanged && m_scene && scene() && m_node) {
        m_scene->handleNodeMoved(this);
    }
    return QGraphicsItem::itemChange(change, value);
}

void DialogueScene::NodeView::paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
                                    QWidget* widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);

    if (!m_node) {
        return;
    }

    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRectF body(-Width / 2, -Height / 2, Width, Height);
    const bool selected = isSelected();

    // Drop shadow
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(0, 0, 0, 70));
    painter->drawRoundedRect(body.translated(3, 3), 8, 8);

    // Body
    painter->setBrush(selected ? QColor(26, 62, 42) : QColor(58, 60, 68));
    painter->setPen(QPen(selected ? QColor(0, 210, 130) : QColor(100, 104, 116),
                         selected ? 2.5 : 1.5));
    painter->drawRoundedRect(body, 8, 8);

    // Speaker header
    QFont font = painter->font();
    font.setBold(true);
    font.setPointSize(10);
    painter->setFont(font);
    painter->setPen(selected ? QColor(0, 230, 150) : QColor(235, 235, 240));

    const QString speaker = m_node->speaker().isEmpty() ? QStringLiteral("Unnamed") : m_node->speaker();
    painter->drawText(QRectF(-Width / 2 + 12, -Height / 2 + 6, Width - 24, 20),
                      Qt::AlignLeft | Qt::AlignVCenter, speaker);

    painter->setPen(QPen(selected ? QColor(0, 150, 95) : QColor(85, 88, 98), 1.0));
    painter->drawLine(QPointF(-Width / 2 + 10, -Height / 2 + 28),
                      QPointF(Width / 2 - 10, -Height / 2 + 28));

    // Dialogue text
    font.setBold(false);
    font.setPointSize(8);
    painter->setFont(font);
    painter->setPen(QColor(200, 202, 210));

    QString text = m_node->dialogueText().simplified();
    if (text.isEmpty()) {
        text = QStringLiteral("(no dialogue text)");
        painter->setPen(QColor(150, 150, 155));
    }
    painter->drawText(QRectF(-Width / 2 + 12, -Height / 2 + 34, Width - 24, Height - 66),
                      Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, text);

    // Player option count
    const int optionCount = m_node->playerOptions().size();
    if (optionCount > 0) {
        font.setPointSize(7);
        painter->setFont(font);
        painter->setPen(QColor(110, 180, 245));
        painter->drawText(QRectF(-Width / 2 + 12, Height / 2 - 20, Width / 2 - 20, 14),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          QString("%1 option(s)").arg(optionCount));
    }

    // Node ID
    font.setPointSize(7);
    painter->setFont(font);
    painter->setPen(QColor(145, 145, 155));
    painter->drawText(QRectF(-Width / 2 + 12, Height / 2 - 20, Width - 24, 14),
                      Qt::AlignRight | Qt::AlignVCenter, m_node->id());

    // Ports
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(90, 140, 245));
    painter->drawEllipse(QPointF(-Width / 2, 0), 6, 6);
    painter->setBrush(QColor(0, 200, 120));
    painter->drawEllipse(QPointF(Width / 2, 0), 6, 6);
}

// ---------------------------------------------------------------------------
// ConnectionView
// ---------------------------------------------------------------------------

DialogueScene::ConnectionView::ConnectionView(DialogueScene* scene, const QString& fromId,
                                              const QString& toId)
    : m_scene(scene)
    , m_fromId(fromId)
    , m_toId(toId)
{
}

QRectF DialogueScene::ConnectionView::boundingRect() const
{
    return m_bounds;
}

QPainterPath DialogueScene::ConnectionView::shape() const
{
    QPainterPathStroker stroker;
    stroker.setWidth(12.0);
    return stroker.createStroke(m_path);
}

void DialogueScene::ConnectionView::updateGeometry()
{
    if (!m_scene) {
        return;
    }

    NodeView* from = m_scene->nodeView(m_fromId);
    NodeView* to = m_scene->nodeView(m_toId);
    if (!from || !to) {
        return;
    }

    prepareGeometryChange();
    m_p1 = from->outputPortScenePos();
    m_p2 = to->inputPortScenePos();

    const qreal dx = qMax(50.0, qAbs(m_p2.x() - m_p1.x()) * 0.5);
    const QPointF c1 = m_p1 + QPointF(dx, 0);
    m_c2 = m_p2 - QPointF(dx, 0);

    m_path = QPainterPath(m_p1);
    m_path.cubicTo(c1, m_c2, m_p2);
    m_bounds = m_path.boundingRect().adjusted(-16, -16, 16, 16);
    update();
}

void DialogueScene::ConnectionView::paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
                                          QWidget* widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);

    NodeView* from = m_scene ? m_scene->nodeView(m_fromId) : nullptr;
    NodeView* to = m_scene ? m_scene->nodeView(m_toId) : nullptr;
    if (!from || !to) {
        return;
    }

    const bool highlighted = from->isSelected() || to->isSelected();
    const QColor color = highlighted ? QColor(0, 200, 120) : QColor(140, 144, 156);

    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(color, highlighted ? 2.5 : 2.0));
    painter->drawPath(m_path);

    // Arrow head, tangent at the end of the curve is horizontal
    const qreal angle = qAtan2(m_p2.y() - m_c2.y(), m_p2.x() - m_c2.x());
    const qreal arrowSize = 10.0;
    const QPointF arrowP1 = m_p2 - QPointF(arrowSize * qCos(angle - 0.5),
                                           arrowSize * qSin(angle - 0.5));
    const QPointF arrowP2 = m_p2 - QPointF(arrowSize * qCos(angle + 0.5),
                                           arrowSize * qSin(angle + 0.5));

    painter->setBrush(color);
    painter->setPen(Qt::NoPen);
    painter->drawPolygon(QPolygonF() << m_p2 << arrowP1 << arrowP2);
}

} // namespace Fallout2
