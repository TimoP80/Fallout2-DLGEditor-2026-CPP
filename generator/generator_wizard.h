#pragma once

#include <QDialog>

#include "generator/dialogue_generator.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

namespace Fallout2 {

class AiClient;

//! \brief Writes a new dialogue from a short brief and saves it as a project
/*!
 * The user fills in the NPC, the topic and the tone. The tool either sends
 * the brief to an OpenAI-compatible AI service or uses the built-in
 * templates. The result is shown for review, then saved as a `.f2dialogue`
 * project that VaultScript opens.
 */
class GeneratorWizard : public QDialog
{
    Q_OBJECT

public:
    explicit GeneratorWizard(QWidget* parent = nullptr);

    //! Write the generated dialogue to \p path; no dialog is shown
    bool saveProjectFile(const QString& path);

private slots:
    void onGenerate();
    void onUseOllama();
    void onModelsReady(const QStringList& names);
    void onSaveProject();
    void onAiFinished(const QString& reply);
    void onAiFailed(const QString& message);
    void onBriefChanged();

private:
    DialogueBrief brief() const;
    void setBusy(bool busy);
    void showSpec(const DialogueSpec& spec);
    void loadSettings();
    void saveSettings() const;

    QLineEdit* m_npcEdit{nullptr};
    QLineEdit* m_playerEdit{nullptr};
    QLineEdit* m_topicEdit{nullptr};
    QComboBox* m_toneCombo{nullptr};
    QLineEdit* m_settingEdit{nullptr};
    QLineEdit* m_languageEdit{nullptr};
    QSpinBox* m_nodeCountSpin{nullptr};
    QSpinBox* m_optionsSpin{nullptr};
    QCheckBox* m_combatCheck{nullptr};

    QCheckBox* m_aiCheck{nullptr};
    QLineEdit* m_urlEdit{nullptr};
    QLineEdit* m_modelEdit{nullptr};
    QLineEdit* m_keyEdit{nullptr};

    QPlainTextEdit* m_preview{nullptr};
    QLabel* m_statusLabel{nullptr};
    QPushButton* m_ollamaButton{nullptr};
    QPushButton* m_generateButton{nullptr};
    QPushButton* m_saveButton{nullptr};

    AiClient* m_client{nullptr};
    DialogueSpec m_spec;
};

} // namespace Fallout2
