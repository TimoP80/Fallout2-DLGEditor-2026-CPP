#pragma once

#include <QString>
#include <QStringList>
#include <QJsonObject>

namespace Fallout2 {

class DialogueModel;

//! \brief Snapshot of a document, for rollback
/*!
 * A plugin may change many nodes before it fails. The transaction keeps the
 * document JSON from before the run, so the editor can put the document back
 * exactly as it was. The model has no undo stack, so this snapshot is the
 * undo step for a plugin run.
 */
class DocumentTransaction
{
public:
    explicit DocumentTransaction(DialogueModel& model);

    void begin();

    //! Restore the snapshot taken by begin()
    void rollback();

    //! End the transaction and keep the current document
    void commit();

    bool isActive() const { return m_active; }

    //! True when the document differs from the snapshot
    bool changed() const;

    //! Number of changed node fields: speaker, text, comments, position, options
    int changedFieldCount() const;

    //! Issues that the document has now but did not have before the run
    QStringList newValidationIssues() const;

    const QJsonObject& before() const { return m_before; }
    QJsonObject current() const;

private:
    DialogueModel& m_model;
    QJsonObject m_before;
    QStringList m_issuesBefore;
    bool m_active{false};
};

} // namespace Fallout2
