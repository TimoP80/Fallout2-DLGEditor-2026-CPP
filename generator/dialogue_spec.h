#pragma once

#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>

namespace Fallout2 {

class DialogueModel;

//! One player reply in a generated dialogue
struct GeneratedOption
{
    QString text;      //!< What the player says
    QString target;    //!< Key of another generated node, "end" or "combat"
};

//! One dialogue line in a generated dialogue
struct GeneratedNode
{
    QString key;       //!< Short name that the options use, e.g. "start"
    QString speaker;   //!< Who talks
    QString text;      //!< The spoken line
    QString comment;   //!< Note for the writer (may be empty)
    QVector<GeneratedOption> options;
};

//! \brief A generated dialogue, ready to review and insert into a project
/*!
 * The data is plain text. It comes from an AI reply or from the built-in
 * templates, so the parser must fix small faults in the reply.
 */
struct DialogueSpec
{
    QString title;
    QVector<GeneratedNode> nodes;

    //! True when the dialogue has at least one node with a line
    bool isValid() const;

    //! Review text for the wizard preview
    QString toPlainText() const;

    //! Read a dialogue from a JSON reply; fixes known node keys, "end" and "combat"
    static DialogueSpec fromJson(const QString& text, QString* error = nullptr);
};

//! The nodes that were added to the model
struct AppliedDialogue
{
    QString startNodeId;
    QStringList nodeIds;
};

//! Add every node of \p spec to \p model and lay them out from \p origin.
/*!
 * Unknown option targets end the dialogue, so the model never holds a
 * link to a missing node.
 */
AppliedDialogue applyDialogue(const DialogueSpec& spec, DialogueModel& model,
                              const QPointF& origin = QPointF(80, 80));

} // namespace Fallout2
