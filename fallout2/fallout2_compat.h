#pragma once

#include <QObject>
#include <QSharedPointer>
#include <QJsonObject>
#include <QVector>
#include <QString>
#include <QStringList>

#include "core/model/dialogue_model.h"
#include "core/model/node.h"

namespace Fallout2 {

//! \brief Result of an export to a Fallout 2 file
struct ExportResult
{
    bool success{false};      //!< True when the file was written
    QString error;            //!< Error message when success is false
    QStringList warnings;     //!< Non-fatal problems found during export
    int entriesWritten{0};    //!< Number of .msg entries or .ssl procedures
};

//! \brief Data container for parsed .msg message files
/*!
 * The .msg format is Fallout 2's binary resource format for storing
 * NPC dialogue and associated audio. Full format specification requires
 * reverse-engineering; currently only basic skeleton support is provided.
 */
struct MsgData
{
    QString filePath;          //!< Path to the .msg file
    QByteArray rawData;        //!< Raw binary content of the file
    bool parseSuccessful;      //!< Whether parsing completed successfully
    QString warning;           //!< Warning message about parsing limitations
};

//! \brief Data container for parsed .ssl script source files
/*!
 * .ssl files contain Fallout 2 script source code. The format uses a
 * C-like syntax with function calls such as Talk(), Attack(), etc.
 * Community modders have partially documented the syntax.
 */
struct SslData
{
    QString sourcePath;        //!< Path to the .ssl file
    QString sourceText;        //!< Full source text content
    QVector<QString> scriptCalls;  //!< Extracted script function calls
    bool parseSuccessful;      //!< Whether parsing completed successfully
};

//! \brief Main compatibility module for Fallout 2 dialogue resources
/*!
 * Provides import/export support for Fallout 2 native format resources,
 * including .msg message files and .ssl script source files.
 * 
 * All operations that could modify original game files require explicit
 * user confirmation. Unsupported constructs are reported rather than
 * silently discarded.
 */
class Fallout2Compat : public QObject
{
    Q_OBJECT

public:
    explicit Fallout2Compat(QObject* parent = nullptr);
    ~Fallout2Compat();

    //! Folder of the Fallout 2 headers, used by the .ssl `#include` lines
    /*!
     * The default is `..\\headers`, which is correct when the script is
     * compiled in the game's `scripts` folder. Set the folder of `define.h`
     * and `command.h` to compile the script anywhere.
     */
    void setHeadersPath(const QString& path);

    //! Current headers folder
    QString headersPath() const;

    //! Parse a Fallout 2 .msg message file
    QSharedPointer<MsgData> parseMsgFile(const QString& filePath);

    //! Write dialogue data to a .msg file (requires format knowledge)
    bool writeMsgFile(const QSharedPointer<MsgData>& data, const QString& filePath);

    //! Export the model text to a Fallout 2 .msg file
    /*!
     * Writes one line per node text and per player option text, in the
     * format `{id}{}{text}`. Message IDs start at 100 and follow the
     * model order, so the matching .ssl export uses the same IDs.
     */
    ExportResult exportMsg(DialogueModel* model, const QString& filePath) const;

    //! Export the model as a Fallout 2 dialogue .ssl script
    /*!
     * Fills the FMF Dialogue Tool template `basic_dialogue.ssl`: the node
     * headers and procedures go into the design section. Node text becomes
     * `Reply(id)`, node options become `NOption(id,target,reaction)`, combat
     * links go to Node998 and end-dialogue links go to Node999.
     */
    ExportResult exportSsl(DialogueModel* model, const QString& filePath) const;

    //! Parse a Fallout 2 .ssl script source file
    QSharedPointer<SslData> parseSslFile(const QString& filePath);

    //! Get resource references from a dialogue node
    QVector<QString> getResourceReferences(const QSharedPointer<Node>& dialogueNode);

    //! Validate parsed .msg data
    QStringList validateMsgData(const QSharedPointer<MsgData>& data);

    //! Convert Fallout 2 native data to editor JSON project format
    QJsonObject convertToEditorFormat(
        const QSharedPointer<MsgData>& msgData,
        const QSharedPointer<SslData>& sslData);

private:
    QString m_headersPath{QStringLiteral("..\\headers")};  //!< Header folder for .ssl export
};

} // namespace Fallout2