#pragma once

#include <QString>
#include <QStringList>

#include "core/model/dialogue_model.h"

namespace Fallout2 {

//! \brief Result of importing a Fan Made Fallout Dialogue Tool file
struct FmfImportResult
{
    bool success{false};    //!< True when at least one node was read
    QString error;          //!< Error message when success is false
    QStringList warnings;   //!< Content that was changed or skipped
    int nodeCount{0};       //!< Nodes written to the model
    int optionCount{0};     //!< Player options written to the model
    int floatNodeCount{0};  //!< Float nodes written to the model
};

//! \brief Reader for .fmf dialogue files
/*!
 * FMF is the text format of the Fan Made Fallout Dialogue Tool. The
 * grammar comes from src/fmf.pas in the FMF tool source.
 *
 * Node text becomes the node dialogue text, node "notes" become comments,
 * each "playertext" becomes a player option, and the option "linkto"
 * value becomes the target: another node name, "combat", or "done"
 * (end dialogue).
 */
class FmfImporter
{
public:
    FmfImporter() = default;

    //! Read a .fmf file and fill the model with its nodes
    FmfImportResult importFile(DialogueModel* model, const QString& filePath) const;

    //! Read .fmf text and fill the model with its nodes
    FmfImportResult importText(DialogueModel* model, const QString& text) const;
};

} // namespace Fallout2
