#include "preview/preview_window.h"

#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace Fallout2 {

PreviewWindow::PreviewWindow(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
}

PreviewWindow::~PreviewWindow() = default;

void PreviewWindow::setupUI()
{
    auto* layout = new QVBoxLayout(this);

    m_startLabel = new QLabel("Start: (select a node)", this);
    m_startLabel->setStyleSheet("color: #9aa0aa;");
    layout->addWidget(m_startLabel);

    m_npcSpeechLabel = new QLabel("No project loaded.", this);
    m_npcSpeechLabel->setWordWrap(true);
    m_npcSpeechLabel->setTextFormat(Qt::RichText);
    m_npcSpeechLabel->setStyleSheet(
        "QLabel { font-size: 14px; padding: 8px; border: 1px solid #555; "
        "background: #1e1f22; color: #b8f5b0; }");
    layout->addWidget(m_npcSpeechLabel, 1);

    m_responsesList = new QListWidget(this);
    m_responsesList->setFocusPolicy(Qt::StrongFocus);
    m_responsesList->setMaximumHeight(120);
    connect(m_responsesList, &QListWidget::itemDoubleClicked, this, &PreviewWindow::onSelectResponse);
    layout->addWidget(m_responsesList);

    auto* buttonLayout = new QHBoxLayout();
    m_selectResponseBtn = new QPushButton("Select Response", this);
    m_selectResponseBtn->setEnabled(false);
    connect(m_selectResponseBtn, &QPushButton::clicked, this, &PreviewWindow::onSelectResponse);
    buttonLayout->addWidget(m_selectResponseBtn);

    m_resetBtn = new QPushButton("Restart", this);
    connect(m_resetBtn, &QPushButton::clicked, this, &PreviewWindow::onReset);
    buttonLayout->addWidget(m_resetBtn);

    m_replayBtn = new QPushButton("Replay", this);
    connect(m_replayBtn, &QPushButton::clicked, this, &PreviewWindow::onReplay);
    buttonLayout->addWidget(m_replayBtn);

    m_debugBtn = new QPushButton("Debug Trace", this);
    connect(m_debugBtn, &QPushButton::clicked, this, &PreviewWindow::onDebugTrace);
    buttonLayout->addWidget(m_debugBtn);
    layout->addLayout(buttonLayout);

    m_historyLabel = new QLabel("History: none", this);
    m_historyLabel->setWordWrap(true);
    m_historyLabel->setStyleSheet("color: #9aa0aa;");
    layout->addWidget(m_historyLabel);
}

void PreviewWindow::setModel(DialogueModel* model)
{
    if (m_model == model) {
        return;
    }
    m_model = model;
    m_currentNodeId.clear();
    m_startNodeId.clear();
    m_history.clear();
    m_responsesList->clear();
    m_selectResponseBtn->setEnabled(false);
    m_startLabel->setText("Start: (select a node)");
    m_npcSpeechLabel->setText(model ? "Select a node and press Preview." : "No project loaded.");
    m_historyLabel->setText("History: none");
}

void PreviewWindow::startAtNode(const QString& nodeId)
{
    if (!m_model) {
        return;
    }

    const QSharedPointer<Node> node = m_model->node(nodeId);
    if (!node) {
        m_npcSpeechLabel->setText(QString("Node not found: %1").arg(nodeId.toHtmlEscaped()));
        return;
    }

    if (m_startNodeId.isEmpty()) {
        m_startNodeId = nodeId;
        m_history.clear();
        m_startLabel->setText("Start: " + nodeId);
    }

    m_currentNodeId = nodeId;
    m_history.append(nodeId);

    QString html = QString("<b>%1</b><br>%2")
        .arg(node->speaker().isEmpty() ? QStringLiteral("NPC") : node->speaker().toHtmlEscaped(),
             node->dialogueText().toHtmlEscaped().replace("\n", "<br>"));
    m_npcSpeechLabel->setText(html);

    m_responsesList->clear();

    const QVector<PlayerOption> options = node->playerOptions();
    int responseCount = 0;

    if (!options.isEmpty()) {
        // The node has player options: show them in script order
        for (const PlayerOption& option : options) {
            const QString text = option.text.trimmed().isEmpty()
                ? QStringLiteral("(no text)")
                : option.text.simplified();

            QString label;
            switch (option.targetType) {
            case PlayerOption::TargetType::Node: {
                const QSharedPointer<Node> dest = m_model->node(option.targetNodeId);
                const QString target = dest
                    ? QString("%1: %2").arg(
                          dest->speaker().isEmpty() ? dest->id() : dest->speaker(),
                          dest->dialogueText().simplified())
                    : QString("Missing node %1").arg(option.targetNodeId);
                label = QString("%1  ->  %2").arg(text, target);
                break;
            }
            case PlayerOption::TargetType::Combat:
                label = QString("%1  ->  [Combat]").arg(text);
                break;
            case PlayerOption::TargetType::EndDialogue:
                label = QString("%1  ->  [End dialogue]").arg(text);
                break;
            }

            auto* item = new QListWidgetItem(label, m_responsesList);
            item->setData(Qt::UserRole, option.targetNodeId);
            item->setData(Qt::UserRole + 1, int(option.targetType));
            item->setData(Qt::UserRole + 2, text);
            ++responseCount;
        }
    } else {
        // Older projects: follow the plain node connections
        const QStringList destinations = m_model->outgoingConnections().value(nodeId);
        for (const QString& destId : destinations) {
            const QSharedPointer<Node> dest = m_model->node(destId);
            const QString label = dest
                ? QString("%1: %2").arg(dest->speaker().isEmpty() ? destId : dest->speaker(),
                                        dest->dialogueText().simplified())
                : QString("Missing node %1").arg(destId);
            auto* item = new QListWidgetItem(label, m_responsesList);
            item->setData(Qt::UserRole, destId);
            item->setData(Qt::UserRole + 1, int(PlayerOption::TargetType::Node));
            ++responseCount;
        }
    }

    const bool hasResponses = responseCount > 0;
    if (!hasResponses) {
        new QListWidgetItem("(End of conversation)", m_responsesList);
    }
    m_selectResponseBtn->setEnabled(hasResponses);
    m_historyLabel->setText("History: " + m_history.join(" -> "));
}

void PreviewWindow::resetToStart()
{
    if (m_startNodeId.isEmpty()) {
        return;
    }
    const QString start = m_startNodeId;
    m_startNodeId.clear();
    startAtNode(start);
}

void PreviewWindow::onSelectResponse()
{
    if (!m_model) {
        return;
    }

    QListWidgetItem* item = m_responsesList->currentItem();
    if (!item) {
        return;
    }

    const int responseIndex = m_responsesList->row(item);
    const QString destId = item->data(Qt::UserRole).toString();
    const auto targetType = static_cast<PlayerOption::TargetType>(
        item->data(Qt::UserRole + 1).toInt());
    const QString optionText = item->data(Qt::UserRole + 2).toString();
    const QString playerLine = optionText.isEmpty()
        ? QStringLiteral("Player")
        : optionText.toHtmlEscaped();

    if (targetType == PlayerOption::TargetType::Combat) {
        m_history.append("[combat]");
        m_npcSpeechLabel->setText(
            QString("<b>%1</b><br><i>Combat starts.</i>").arg(playerLine));
        m_responsesList->clear();
        new QListWidgetItem("(Combat)", m_responsesList);
        m_selectResponseBtn->setEnabled(false);
        m_historyLabel->setText("History: " + m_history.join(" -> "));
        emit responseSelected(responseIndex);
        return;
    }

    if (targetType == PlayerOption::TargetType::EndDialogue || destId.isEmpty()) {
        m_history.append("[end]");
        m_npcSpeechLabel->setText(
            QString("<b>%1</b><br><i>The conversation ends.</i>").arg(playerLine));
        m_responsesList->clear();
        new QListWidgetItem("(End of conversation)", m_responsesList);
        m_selectResponseBtn->setEnabled(false);
        m_historyLabel->setText("History: " + m_history.join(" -> "));
        emit responseSelected(responseIndex);
        return;
    }

    startAtNode(destId);
    emit responseSelected(responseIndex);
}

void PreviewWindow::onReset()
{
    resetToStart();
}

void PreviewWindow::onReplay()
{
    resetToStart();
}

void PreviewWindow::onDebugTrace()
{
    if (m_currentNodeId.isEmpty() || !m_model) {
        QMessageBox::information(this, "Debug Trace", "No active dialogue.");
        return;
    }

    QString trace = QString("Debug trace for node %1:\n").arg(m_currentNodeId);
    const QSharedPointer<Node> node = m_model->node(m_currentNodeId);
    if (node) {
        trace += QString("Speaker: %1\n").arg(node->speaker());
        trace += QString("Text: %1\n").arg(node->dialogueText());
        trace += QString("Player options: %1\n").arg(node->playerOptions().size());
    }

    const QStringList destinations = m_model->outgoingConnections().value(m_currentNodeId);
    if (destinations.isEmpty()) {
        trace += "No outgoing connections: end of conversation";
    } else {
        trace += "Next node(s): " + destinations.join(", ");
    }

    QMessageBox::information(this, "Debug Trace", trace);
}

} // namespace Fallout2
