#include "graph/view/dialogue_view.h"

#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QWheelEvent>
#include <QtMath>

#include "graph/scene/dialogue_scene.h"

namespace Fallout2 {

DialogueView::DialogueView(QWidget* parent)
    : QGraphicsView(parent)
{
    setRenderHint(QPainter::Antialiasing);
    setDragMode(QGraphicsView::RubberBandDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setViewportUpdateMode(QGraphicsView::BoundingRectViewportUpdate);
    setBackgroundBrush(QColor(30, 30, 34));
    setStyleSheet("QGraphicsView { border: none; }");
}

DialogueView::~DialogueView() = default;

void DialogueView::setScene(DialogueScene* scene)
{
    m_dialogueScene = scene;
    QGraphicsView::setScene(scene);
    if (scene) {
        setSceneRect(scene->sceneRect());
    }
    resetZoom();
}

void DialogueView::applyZoom(qreal factor)
{
    const qreal target = qBound(0.15, m_zoomLevel * factor, 5.0);
    const qreal actual = target / m_zoomLevel;
    if (qFuzzyCompare(actual, 1.0)) {
        return;
    }
    m_zoomLevel = target;
    scale(actual, actual);
    emit zoomChanged(m_zoomLevel);
}

void DialogueView::zoomIn(qreal factor)
{
    applyZoom(factor);
}

void DialogueView::zoomOut(qreal factor)
{
    applyZoom(1.0 / factor);
}

void DialogueView::resetZoom()
{
    m_zoomLevel = 1.0;
    resetTransform();
    emit zoomChanged(m_zoomLevel);
}

void DialogueView::fitAll()
{
    if (!m_dialogueScene) {
        return;
    }

    QRectF bounds = m_dialogueScene->itemsBoundingRect();
    if (bounds.isEmpty()) {
        bounds = m_dialogueScene->sceneRect();
    }
    fitInView(bounds.adjusted(-60, -60, 60, 60), Qt::KeepAspectRatio);
    m_zoomLevel = transform().m11();
    emit zoomChanged(m_zoomLevel);
}

void DialogueView::wheelEvent(QWheelEvent* event)
{
    if (event->angleDelta().y() > 0) {
        zoomIn();
    } else {
        zoomOut();
    }
    event->accept();
}

void DialogueView::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::MiddleButton) {
        m_panning = true;
        m_panStart = event->position().toPoint();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void DialogueView::mouseMoveEvent(QMouseEvent* event)
{
    if (m_panning) {
        const QPoint delta = event->position().toPoint() - m_panStart;
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        m_panStart = event->position().toPoint();
        event->accept();
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
}

void DialogueView::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::MiddleButton) {
        m_panning = false;
        unsetCursor();
        event->accept();
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
}

} // namespace Fallout2
