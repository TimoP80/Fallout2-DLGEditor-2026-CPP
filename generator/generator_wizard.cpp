#include "generator_wizard.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

#include "core/model/dialogue_model.h"
#include "generator/ai_client.h"
#include "generator/dialogue_spec.h"
#include "storage/project_storage.h"

namespace Fallout2 {

GeneratorWizard::GeneratorWizard(QWidget* parent)
    : QDialog(parent)
    , m_client(new AiClient(this))
{
    setWindowTitle(QStringLiteral("Dialogue Generator"));

    m_npcEdit = new QLineEdit(QStringLiteral("Myron"), this);
    m_playerEdit = new QLineEdit(QStringLiteral("Chosen One"), this);
    m_topicEdit = new QLineEdit(QStringLiteral("a job offer"), this);
    m_toneCombo = new QComboBox(this);
    m_toneCombo->addItems({QStringLiteral("Neutral"), QStringLiteral("Friendly"),
                           QStringLiteral("Threatening"), QStringLiteral("Sarcastic"),
                           QStringLiteral("Mysterious")});
    m_settingEdit = new QLineEdit(QStringLiteral("The Den"), this);
    m_languageEdit = new QLineEdit(QStringLiteral("English"), this);
    m_nodeCountSpin = new QSpinBox(this);
    m_nodeCountSpin->setRange(4, 12);
    m_nodeCountSpin->setValue(6);
    m_optionsSpin = new QSpinBox(this);
    m_optionsSpin->setRange(1, 4);
    m_optionsSpin->setValue(2);
    m_combatCheck = new QCheckBox(QStringLiteral("Add one option that starts a fight"), this);

    auto* form = new QFormLayout();
    form->addRow(QStringLiteral("NPC name:"), m_npcEdit);
    form->addRow(QStringLiteral("Player name:"), m_playerEdit);
    form->addRow(QStringLiteral("Topic:"), m_topicEdit);
    form->addRow(QStringLiteral("Tone:"), m_toneCombo);
    form->addRow(QStringLiteral("Place:"), m_settingEdit);
    form->addRow(QStringLiteral("Language:"), m_languageEdit);

    auto* countRow = new QWidget(this);
    auto* countLayout = new QHBoxLayout(countRow);
    countLayout->setContentsMargins(0, 0, 0, 0);
    countLayout->addWidget(m_nodeCountSpin);
    countLayout->addSpacing(12);
    countLayout->addWidget(new QLabel(QStringLiteral("Player options per node:"), countRow));
    countLayout->addWidget(m_optionsSpin);
    countLayout->addStretch(1);
    form->addRow(QStringLiteral("Nodes:"), countRow);
    form->addRow(QString(), m_combatCheck);

    // AI service settings
    auto* aiGroup = new QGroupBox(QStringLiteral("AI service (optional)"), this);
    m_aiCheck = new QCheckBox(QStringLiteral("Use an AI service to write the lines"), aiGroup);
    m_urlEdit = new QLineEdit(QStringLiteral("https://api.openai.com/v1"), aiGroup);
    m_modelEdit = new QLineEdit(QStringLiteral("gpt-4o-mini"), aiGroup);
    m_keyEdit = new QLineEdit(aiGroup);
    m_keyEdit->setEchoMode(QLineEdit::Password);
    m_keyEdit->setPlaceholderText(QStringLiteral("API key (leave empty for Ollama)"));
    m_ollamaButton = new QPushButton(QStringLiteral("Use Ollama (local)"), aiGroup);

    auto* aiHead = new QHBoxLayout();
    aiHead->addWidget(m_aiCheck);
    aiHead->addStretch(1);
    aiHead->addWidget(m_ollamaButton);

    auto* aiForm = new QFormLayout();
    aiForm->addRow(aiHead);
    aiForm->addRow(QStringLiteral("API URL:"), m_urlEdit);
    aiForm->addRow(QStringLiteral("Model:"), m_modelEdit);
    aiForm->addRow(QStringLiteral("API key:"), m_keyEdit);

    auto* aiHint = new QLabel(
        QStringLiteral("OpenAI-compatible chat API. The key is not saved to disk. "
                       "You can also set the F2_AI_API_KEY environment variable. "
                       "For a local Ollama server, press Use Ollama and leave the key empty."),
        aiGroup);
    aiHint->setWordWrap(true);

    auto* aiLayout = new QVBoxLayout(aiGroup);
    aiLayout->addLayout(aiForm);
    aiLayout->addWidget(aiHint);

    // Preview
    m_preview = new QPlainTextEdit(this);
    m_preview->setReadOnly(true);
    m_preview->setPlaceholderText(
        QStringLiteral("Fill in the brief, then press Generate. You can edit the nodes "
                       "in the editor after you save the project."));
    m_preview->setMinimumHeight(180);

    m_statusLabel = new QLabel(QStringLiteral("Fill in the brief, then press Generate."), this);
    m_statusLabel->setWordWrap(true);

    m_generateButton = new QPushButton(QStringLiteral("Generate"), this);
    m_generateButton->setDefault(true);
    m_saveButton = new QPushButton(QStringLiteral("Save Project..."), this);
    m_saveButton->setEnabled(false);
    auto* closeButton = new QPushButton(QStringLiteral("Close"), this);

    auto* buttons = new QHBoxLayout();
    buttons->addWidget(m_generateButton);
    buttons->addWidget(m_saveButton);
    buttons->addStretch(1);
    buttons->addWidget(closeButton);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(aiGroup);
    layout->addWidget(new QLabel(QStringLiteral("<b>Preview</b>"), this));
    layout->addWidget(m_preview, 1);
    layout->addWidget(m_statusLabel);
    layout->addLayout(buttons);

    connect(m_ollamaButton, &QPushButton::clicked, this, &GeneratorWizard::onUseOllama);
    connect(m_client, &AiClient::modelsReady, this, &GeneratorWizard::onModelsReady);
    connect(m_generateButton, &QPushButton::clicked, this, &GeneratorWizard::onGenerate);
    connect(m_saveButton, &QPushButton::clicked, this, &GeneratorWizard::onSaveProject);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_client, &AiClient::finished, this, &GeneratorWizard::onAiFinished);
    connect(m_client, &AiClient::failed, this, &GeneratorWizard::onAiFailed);

    connect(m_aiCheck, &QCheckBox::toggled, this, [this](bool on) {
        m_urlEdit->setEnabled(on);
        m_modelEdit->setEnabled(on);
        m_keyEdit->setEnabled(on);
    });
    m_urlEdit->setEnabled(false);
    m_modelEdit->setEnabled(false);
    m_keyEdit->setEnabled(false);

    connect(m_npcEdit, &QLineEdit::textChanged, this, &GeneratorWizard::onBriefChanged);
    connect(m_playerEdit, &QLineEdit::textChanged, this, &GeneratorWizard::onBriefChanged);
    connect(m_topicEdit, &QLineEdit::textChanged, this, &GeneratorWizard::onBriefChanged);
    connect(m_settingEdit, &QLineEdit::textChanged, this, &GeneratorWizard::onBriefChanged);
    connect(m_languageEdit, &QLineEdit::textChanged, this, &GeneratorWizard::onBriefChanged);
    connect(m_toneCombo, &QComboBox::currentIndexChanged, this, &GeneratorWizard::onBriefChanged);
    connect(m_nodeCountSpin, &QSpinBox::valueChanged, this, &GeneratorWizard::onBriefChanged);
    connect(m_optionsSpin, &QSpinBox::valueChanged, this, &GeneratorWizard::onBriefChanged);
    connect(m_combatCheck, &QCheckBox::toggled, this, &GeneratorWizard::onBriefChanged);

    // Object names let the GUI test find the widgets
    m_npcEdit->setObjectName(QStringLiteral("npcEdit"));
    m_playerEdit->setObjectName(QStringLiteral("playerEdit"));
    m_topicEdit->setObjectName(QStringLiteral("topicEdit"));
    m_toneCombo->setObjectName(QStringLiteral("toneCombo"));
    m_settingEdit->setObjectName(QStringLiteral("settingEdit"));
    m_languageEdit->setObjectName(QStringLiteral("languageEdit"));
    m_nodeCountSpin->setObjectName(QStringLiteral("nodeCountSpin"));
    m_optionsSpin->setObjectName(QStringLiteral("optionsSpin"));
    m_combatCheck->setObjectName(QStringLiteral("combatCheck"));
    m_aiCheck->setObjectName(QStringLiteral("aiCheck"));
    m_urlEdit->setObjectName(QStringLiteral("urlEdit"));
    m_modelEdit->setObjectName(QStringLiteral("modelEdit"));
    m_keyEdit->setObjectName(QStringLiteral("keyEdit"));
    m_ollamaButton->setObjectName(QStringLiteral("ollamaButton"));
    m_preview->setObjectName(QStringLiteral("preview"));
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    m_generateButton->setObjectName(QStringLiteral("generateButton"));
    m_saveButton->setObjectName(QStringLiteral("saveButton"));

    loadSettings();

    resize(760, 720);
}

DialogueBrief GeneratorWizard::brief() const
{
    DialogueBrief result;
    result.npcName = m_npcEdit->text().trimmed();
    result.playerName = m_playerEdit->text().trimmed();
    result.topic = m_topicEdit->text().trimmed();
    result.tone = m_toneCombo->currentText();
    result.setting = m_settingEdit->text().trimmed();
    result.language = m_languageEdit->text().trimmed();
    result.nodeCount = m_nodeCountSpin->value();
    result.optionsPerNode = m_optionsSpin->value();
    result.includeCombat = m_combatCheck->isChecked();
    return result;
}

void GeneratorWizard::loadSettings()
{
    QSettings settings;
    m_urlEdit->setText(settings.value(QStringLiteral("dialogueGenerator/url"),
                                      m_urlEdit->text()).toString());
    m_modelEdit->setText(settings.value(QStringLiteral("dialogueGenerator/model"),
                                        m_modelEdit->text()).toString());

    const QByteArray envKey = qgetenv("F2_AI_API_KEY");
    if (!envKey.isEmpty()) {
        m_keyEdit->setText(QString::fromUtf8(envKey));
    }
}

void GeneratorWizard::saveSettings() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("dialogueGenerator/url"), m_urlEdit->text().trimmed());
    settings.setValue(QStringLiteral("dialogueGenerator/model"), m_modelEdit->text().trimmed());
}

void GeneratorWizard::setBusy(bool busy)
{
    m_generateButton->setEnabled(!busy);
    m_saveButton->setEnabled(!busy && m_spec.isValid());
}

void GeneratorWizard::showSpec(const DialogueSpec& spec)
{
    m_spec = spec;
    m_preview->setPlainText(spec.toPlainText());

    const bool ok = m_spec.isValid();
    m_saveButton->setEnabled(ok);

    if (ok) {
        m_statusLabel->setText(
            QStringLiteral("%1 node(s) ready. Check the text, then save the project.")
                .arg(spec.nodes.size()));
    } else {
        m_statusLabel->setText(QStringLiteral("No dialogue was made. Try again."));
    }
}

void GeneratorWizard::onGenerate()
{
    const DialogueBrief current = brief();
    if (current.npcName.isEmpty() || current.topic.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Generate a Dialogue"),
            QStringLiteral("Fill in the NPC name and the topic first."));
        return;
    }

    m_spec = DialogueSpec();
    m_saveButton->setEnabled(false);
    m_preview->clear();

    if (!m_aiCheck->isChecked()) {
        showSpec(DialogueGenerator::fromTemplate(current));
        return;
    }

    AiSettings ai;
    ai.baseUrl = m_urlEdit->text();
    ai.model = m_modelEdit->text();
    ai.apiKey = m_keyEdit->text().trimmed();

    if (!ai.isUsable()) {
        const auto answer = QMessageBox::question(this, QStringLiteral("No AI key"),
            QStringLiteral("The AI service needs an API key.\n\n"
                           "Do you want the built-in templates to write the dialogue instead?"));
        if (answer == QMessageBox::Yes) {
            showSpec(DialogueGenerator::fromTemplate(current));
        }
        return;
    }

    saveSettings();
    m_client->setSettings(ai);

    setBusy(true);
    m_statusLabel->setText(QStringLiteral("Asking the AI service. This can take some seconds."));
    m_client->request(DialogueGenerator::systemPrompt(), DialogueGenerator::buildPrompt(current));
}

void GeneratorWizard::onUseOllama()
{
    m_aiCheck->setChecked(true);
    m_urlEdit->setText(QStringLiteral("http://localhost:11434/v1"));
    m_keyEdit->clear();

    // Ask the server which models it has, so the model field gets a real name
    AiSettings ai;
    ai.baseUrl = m_urlEdit->text();
    ai.model = m_modelEdit->text();
    m_client->setSettings(ai);
    m_statusLabel->setText(QStringLiteral("Looking for models on the local Ollama server..."));
    m_client->fetchModels();
}

void GeneratorWizard::onModelsReady(const QStringList& names)
{
    if (names.isEmpty()) {
        m_statusLabel->setText(
            QStringLiteral("No answer from the local Ollama server. Start it with \"ollama serve\", "
                           "then set the model name yourself."));
        return;
    }

    const QString current = m_modelEdit->text().trimmed();
    if (!names.contains(current)) {
        m_modelEdit->setText(names.first());
    }

    m_statusLabel->setText(QStringLiteral("Ollama models: %1").arg(names.mid(0, 4).join(", ")));
}

void GeneratorWizard::onAiFinished(const QString& reply)
{
    setBusy(false);

    QString error;
    const DialogueSpec spec = DialogueSpec::fromJson(reply, &error);
    if (!spec.isValid()) {
        m_statusLabel->setText(
            QStringLiteral("The AI reply could not be used. Try again, or clear the AI check box."));
        QMessageBox::warning(this, QStringLiteral("AI Dialogue"),
            QStringLiteral("The reply from the AI service is not usable.\n\n%1\n\n"
                           "You can generate with the built-in templates instead.").arg(error));
        return;
    }

    showSpec(spec);
}

void GeneratorWizard::onAiFailed(const QString& message)
{
    setBusy(false);
    m_statusLabel->setText(
        QStringLiteral("The AI request failed. Check the URL, the model and the key."));
    QMessageBox::warning(this, QStringLiteral("AI Dialogue"),
        QStringLiteral("The AI request failed.\n\n%1").arg(message));
}

void GeneratorWizard::onBriefChanged()
{
    if (!m_spec.isValid()) {
        return;
    }
    m_saveButton->setEnabled(false);
    m_statusLabel->setText(QStringLiteral("The brief changed. Press Generate again."));
}

void GeneratorWizard::onSaveProject()
{
    if (!m_spec.isValid()) {
        return;
    }

    QString suggested = m_npcEdit->text().trimmed().simplified();
    suggested.replace(QChar(' '), QChar('_'));
    if (suggested.isEmpty()) {
        suggested = QStringLiteral("dialogue");
    }
    suggested += QStringLiteral(".f2dialogue");

    const QString path = QFileDialog::getSaveFileName(this,
        QStringLiteral("Save Dialogue Project"), suggested,
        QStringLiteral("Fallout Dialogue Project (*.f2dialogue);;All Files (*)"));
    if (path.isEmpty()) {
        return;
    }

    if (!saveProjectFile(path)) {
        QMessageBox::warning(this, QStringLiteral("Save Project"),
            QStringLiteral("The project could not be written to:\n%1").arg(path));
        return;
    }

    QMessageBox::information(this, QStringLiteral("Save Project"),
        QStringLiteral("Saved %1.\n\nOpen it in VaultScript.")
            .arg(QFileInfo(path).fileName()));
    accept();
}

bool GeneratorWizard::saveProjectFile(const QString& path)
{
    if (!m_spec.isValid() || path.isEmpty()) {
        return false;
    }

    DialogueModel model;
    const AppliedDialogue applied = applyDialogue(m_spec, model);
    if (applied.nodeIds.isEmpty()) {
        return false;
    }

    ProjectStorage storage;
    if (!storage.saveProject(&model, path)) {
        return false;
    }

    m_statusLabel->setText(
        QStringLiteral("Saved %1.").arg(QFileInfo(path).fileName()));
    return true;
}

} // namespace Fallout2
