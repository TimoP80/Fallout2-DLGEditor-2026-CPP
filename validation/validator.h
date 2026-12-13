#pragma once

#include <QObject>
#include <QStringList>
#include "core/model/dialogue_model.h"
#include "fallout2/fallout2_compat.h"

namespace Fallout2 {

//! \brief Categories of validation messages
/*!
 * Validation findings are organized into these three categories
 * so that mod developers can prioritize fixes.
 */
struct ValidationMessages
{
    QStringList errors;    //!< Critical issues that prevent valid export
    QStringList warnings;  //!< Non-critical but important issues
    QStringList info;      //!< Informational messages and suggestions
};

//! \brief Validation diagnostics for dialogue graphs and resources
/*!
 * Checks for common dialogue graph issues including duplicate IDs,
 * missing references, unreachable nodes, invalid conditions, and
 * other problems that mod developers should fix before exporting.
 */
class Validator : public QObject
{
    Q_OBJECT

public:
    explicit Validator(QObject* parent = nullptr);
    ~Validator();

    //! Validate a dialogue model for common issues
    ValidationMessages validateModel(DialogueModel* model);

    //! Validate Fallout 2 specific format data
    ValidationMessages validateFallout2Data(
        const QSharedPointer<MsgData>& msgData,
        const QSharedPointer<SslData>& sslData);
};

} // namespace Fallout2