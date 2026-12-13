#include "editors/text_editor.h"

#include <QPlainTextEdit>
#include <QAction>
#include <QMenu>
#include <QMessageBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QLineEdit>
#include <QTextDocument>
#include <QDebug>

#include <QJsonDocument>
#include <QJsonObject>

namespace Fallout2 {

//! \brief Text editing panel for dialogue metadata and script references
/*!
 * Provides syntax-aware editing for dialogue text, player responses,
 * search/replace, and reference finding.
 */
TextEditor::TextEditor(QWidget* parent)
    : QPlainTextEdit(parent)
{
    setupUI();
}

TextEditor::~TextEditor()
{
}

void TextEditor::setupUI()
{
    // Set up read-only mode by default (for viewing dialogue)
    setReadOnly(true);
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setUndoRedoEnabled(true);

    // Connect signals for text changes
    connect(document(), &QTextDocument::modificationChanged, this, &TextEditor::modificationChanged);

    // Initial state
    document()->setModified(false);
}

QString TextEditor::documentText() const
{
    return toPlainText();
}

void TextEditor::setDocumentText(const QString& text)
{
    setPlainText(text);
    document()->setModified(false);
}

bool TextEditor::hasUnsavedChanges() const
{
    return document()->isModified();
}

void TextEditor::clear()
{
    QPlainTextEdit::clear();
    document()->setModified(false);
}

bool TextEditor::find(const QString& searchText, QTextDocument::FindFlags flags)
{
    m_lastFindText = searchText;
    return QPlainTextEdit::find(searchText, flags);
}

void TextEditor::findNext()
{
    if (m_lastFindText.isEmpty()) {
        return;
    }
    find(m_lastFindText, QTextDocument::FindFlags());
}

void TextEditor::findPrevious()
{
    if (m_lastFindText.isEmpty()) {
        return;
    }
    find(m_lastFindText, QTextDocument::FindBackward);
}

void TextEditor::setupFindActions(QAction* findAction, QAction* findNextAction, QAction* findPrevAction)
{
    m_findAction = findAction;
    m_findNextAction = findNextAction;
    m_findPrevAction = findPrevAction;

    connect(m_findAction, &QAction::triggered, this, &TextEditor::findDialog);
    connect(m_findNextAction, &QAction::triggered, this, &TextEditor::findNext);
    connect(m_findPrevAction, &QAction::triggered, this, &TextEditor::findPrevious);
}

void TextEditor::findDialog()
{
    bool ok;
    QString text = QInputDialog::getText(this, "Find", "Find:", QLineEdit::Normal,
                                         m_lastFindText, &ok);
    if (ok && !text.isEmpty()) {
        find(text, QTextDocument::FindCaseSensitively);
    }
}

//! \brief JSON format adapter for native project files
/*!
 * Handles import/export of .f2dialogue JSON project format.
 */
JsonFormat::JsonFormat(QObject* parent)
    : QObject(parent)
{
}

JsonFormat::~JsonFormat()
{
}

QJsonObject JsonFormat::serialize(const DialogueModel& model)
{
    return model.toJson();
}

bool JsonFormat::deserialize(DialogueModel& model, const QJsonObject& json)
{
    return model.fromJson(json);
}

QString JsonFormat::formatName() const
{
    return "Fallout 2 Dialogue Project (*.f2dialogue)";
}

bool JsonFormat::canRead(const QString& filePath) const
{
    QFileInfo info(filePath);
    return info.suffix().toLower() == "f2dialogue";
}

} // namespace Fallout2