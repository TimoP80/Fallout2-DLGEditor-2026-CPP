#pragma once

#include <QGraphicsView>
#include <QPoint>

namespace Fallout2 {

class DialogueScene;

//! \brief Graphics view for the dialogue node editor
/*!
 * Provides wheel zooming, middle-button panning and rubber-band
 * selection for the dialogue graph.
 */
class DialogueView : public QGraphicsView
{
    Q_OBJECT

public:
    explicit DialogueView(QWidget* parent = nullptr);
    ~DialogueView() override;

    //! Set the scene to display
    void setScene(DialogueScene* scene);

    //! Get the current dialogue scene
    DialogueScene* dialogueScene() const { return m_dialogueScene; }

    //! Zoom in by the given factor
    void zoomIn(qreal factor = 1.2);

    //! Zoom out by the given factor
    void zoomOut(qreal factor = 1.2);

    //! Reset zoom to default (1.0)
    void resetZoom();

    //! Fit all nodes in the view
    void fitAll();

    //! Get current zoom level
    qreal zoomLevel() const { return m_zoomLevel; }

signals:
    //! Emitted when zoom level changes
    void zoomChanged(qreal newLevel);

protected:
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    void applyZoom(qreal factor);

    DialogueScene* m_dialogueScene{nullptr};
    qreal m_zoomLevel{1.0};
    bool m_panning{false};
    QPoint m_panStart;
};

} // namespace Fallout2
