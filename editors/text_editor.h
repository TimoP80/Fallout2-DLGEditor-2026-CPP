#pragma once

#include <QPlainTextEdit>
#include <QWidget>
#include <QObject>
#include <QJsonObject>
#include <QAction>
#include <QTextDocument>

#include "core/model/dialogue_model.h"

namespace Fallout2 {

//! \brief Text editing panel for dialogue metadata and script references
/*!
 * Provides syntax-aware editing for dialogue text, player responses,
 * search/replace, and reference finding.
 */
class TextEditor : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit TextEditor(QWidget* parent = nullptr);
    ~TextEditor();

    //! Get the current document text
    QString documentText() const;

    //! Set the document text
    void setDocumentText(const QString& text);

    //! Check if there are unsaved changes
    bool hasUnsavedChanges() const;

    //! Clear the editor
    void clear();

    //! Find the text; returns true when it was found
    bool find(const QString& searchText, QTextDocument::FindFlags flags = QTextDocument::FindFlags());

    //! Find the next occurrence of the last search
    void findNext();

    //! Find the previous occurrence of the last search
    void findPrevious();

    //! Attach the menu actions for the find commands
    void setupFindActions(QAction* findAction, QAction* findNextAction, QAction* findPrevAction);

    //! Ask the user for a search string
    void findDialog();

signals:
    //! Emitted when the document modification state changes
    void modificationChanged(bool modified);

private:
    void setupUI();

    QAction* m_findAction{nullptr};
    QAction* m_findNextAction{nullptr};
    QAction* m_findPrevAction{nullptr};
    QString m_lastFindText;
};

 //! \brief JSON format adapter for native project files
 /*!
  * Handles import/export of .f2dialogue JSON project format.
  */
class JsonFormat : public QObject
{
    Q_OBJECT

public:
    explicit JsonFormat(QObject* parent = nullptr);
    ~JsonFormat();

    //! Serialize a dialogue model to JSON
    QJsonObject serialize(const DialogueModel& model);

    //! Deserialize JSON into a dialogue model
    bool deserialize(DialogueModel& model, const QJsonObject& json);

    //! Get the format name/filter string
    QString formatName() const;

    //! Check if a file can be read by this format
    bool canRead(const QString& filePath) const;
};

} // namespace Fallout2