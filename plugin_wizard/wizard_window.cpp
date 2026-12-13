#include "wizard_window.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

#include "plugin_project_writer.h"

WizardWindow::WizardWindow(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("Plugin Creation Tool");

    m_nameEdit = new QLineEdit("My Text Plugin", this);
    m_idEdit = new QLineEdit("com.example.my_text_plugin", this);
    m_authorEdit = new QLineEdit(this);
    m_labelEdit = new QLineEdit("Run My Text Plugin", this);

    m_descriptionEdit = new QPlainTextEdit(this);
    m_descriptionEdit->setPlaceholderText("What does the plugin do?");
    m_descriptionEdit->setMaximumHeight(70);

    m_categoryCombo = new QComboBox(this);
    m_categoryCombo->setObjectName(QStringLiteral("pluginCategory"));
    for (int i = 0; i < f2::kCategoryCount; ++i) {
        const auto category = static_cast<f2::Category>(i);
        m_categoryCombo->addItem(PluginProjectWriter::categoryLabel(category), i);
    }

    m_outputEdit = new QLineEdit(this);
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    m_outputEdit->setText(QDir(documents).filePath("Fallout2Plugins"));

    auto* browseButton = new QPushButton("Browse...", this);
    auto* outputRow = new QHBoxLayout();
    outputRow->addWidget(m_outputEdit, 1);
    outputRow->addWidget(browseButton);

    auto* form = new QFormLayout();
    form->addRow("Plugin name:", m_nameEdit);
    form->addRow("Plugin ID:", m_idEdit);
    form->addRow("Author:", m_authorEdit);
    form->addRow("Menu entry:", m_labelEdit);
    form->addRow("Description:", m_descriptionEdit);
    form->addRow("Plugin type:", m_categoryCombo);
    form->addRow("Output folder:", outputRow);

    auto* generateButton = new QPushButton("Create plugin project", this);
    generateButton->setDefault(true);
    m_openButton = new QPushButton("Open folder", this);
    m_openButton->setEnabled(false);
    auto* closeButton = new QPushButton("Close", this);

    auto* buttons = new QHBoxLayout();
    buttons->addWidget(generateButton);
    buttons->addWidget(m_openButton);
    buttons->addStretch(1);
    buttons->addWidget(closeButton);

    m_resultLabel = new QLabel(this);
    m_resultLabel->setWordWrap(true);
    m_resultLabel->setText("Fill in the fields, then create the project.");

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_resultLabel);
    layout->addLayout(buttons);

    connect(generateButton, &QPushButton::clicked, this, &WizardWindow::onGenerate);
    connect(browseButton, &QPushButton::clicked, this, &WizardWindow::onBrowse);
    connect(m_openButton, &QPushButton::clicked, this, &WizardWindow::onOpenFolder);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::close);

    resize(640, 380);
}

void WizardWindow::onBrowse()
{
    const QString folder = QFileDialog::getExistingDirectory(this, "Output Folder",
        m_outputEdit->text());
    if (!folder.isEmpty()) {
        m_outputEdit->setText(QDir::toNativeSeparators(folder));
    }
}

void WizardWindow::onGenerate()
{
    QString error;
    QString folder;
    if (!writeProject(&error, &folder)) {
        QMessageBox::warning(this, "Create plugin", error);
        return;
    }

    m_lastFolder = folder;
    m_openButton->setEnabled(true);
    m_resultLabel->setText(
        QString("Project created in %1.\nRun build.bat, then copy %2.dll into the "
                "dialogue-plugins folder next to the editor.")
            .arg(QDir::toNativeSeparators(folder), PluginProjectWriter::makeSlug(m_nameEdit->text())));
}

void WizardWindow::onOpenFolder()
{
    if (m_lastFolder.isEmpty()) {
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_lastFolder));
}

bool WizardWindow::writeProject(QString* error, QString* folder)
{
    PluginProjectRequest request;
    request.name = m_nameEdit->text();
    request.id = m_idEdit->text();
    request.author = m_authorEdit->text();
    request.description = m_descriptionEdit->toPlainText();
    request.actionLabel = m_labelEdit->text();
    request.outputFolder = m_outputEdit->text();
    request.category = static_cast<f2::Category>(m_categoryCombo->currentData().toInt());

    return PluginProjectWriter::write(request, folder, error);
}
