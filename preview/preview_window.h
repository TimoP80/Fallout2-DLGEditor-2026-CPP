#pragma once

#include <QWidget>
#include <QStringList>

#include "core/model/dialogue_model.h"

class QLabel;
class QListWidget;
class QPushButton;

namespace Fallout2 {

//! \brief Dialogue simulator for interactive preview
/*!
 * Lets developers play through a conversation as if interacting
 * with an NPC in the game. Follows the outgoing connections of
 * each node and shows every available response.
 */
class PreviewWindow : public QWidget
{
    Q_OBJECT

public:
    explicit PreviewWindow(QWidget* parent = nullptr);
    ~PreviewWindow() override;

    //! Set the dialogue model for preview
    void setModel(DialogueModel* model);

    //! Start preview at a specific node ID
    void startAtNode(const QString& nodeId);

    //! Get the model used for preview
    DialogueModel* model() const { return m_model; }

signals:
    //! Emitted when a response is selected during preview
    void responseSelected(int responseIndex);

private slots:
    void onSelectResponse();
    void onReset();
    void onReplay();
    void onDebugTrace();

private:
    void setupUI();
    void resetToStart();

    DialogueModel* m_model{nullptr};
    QString m_currentNodeId;
    QString m_startNodeId;
    QStringList m_history;

    QLabel* m_startLabel{nullptr};
    QLabel* m_npcSpeechLabel{nullptr};
    QListWidget* m_responsesList{nullptr};
    QPushButton* m_selectResponseBtn{nullptr};
    QPushButton* m_resetBtn{nullptr};
    QPushButton* m_replayBtn{nullptr};
    QPushButton* m_debugBtn{nullptr};
    QLabel* m_historyLabel{nullptr};
};

} // namespace Fallout2
