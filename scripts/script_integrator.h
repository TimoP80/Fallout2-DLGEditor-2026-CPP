#pragma once

#include <QObject>
#include <QSharedPointer>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <QFileInfo>

#include "core/model/dialogue_model.h"

namespace Fallout2 {

//! \brief Result of a script compilation process
struct CompilationResult
{
    int exitCode;           //!< Process exit code
    bool success;           //!< Whether compilation succeeded
    QString standardOutput; //!< Standard output from compiler
    QString standardError;  //!< Standard error from compiler ('stderr' is a Windows macro)
    QString error;          //!< Error message if compilation failed
};

//! \brief Script integration and compiler process management
/*!
 * Handles association of dialogue nodes with Fallout 2 script files,
 * browsing referenced scripts, and integration with external script
 * compilers (e.g., FO2script compiler from the modding toolkit).
 */
class ScriptIntegrator : public QObject
{
    Q_OBJECT

public:
    explicit ScriptIntegrator(QObject* parent = nullptr);
    ~ScriptIntegrator();

    //! Set the Fallout 2 mod directory path
    void setFo2Directory(const QString& dir);

    //! Set the script compiler executable path and arguments
    void setCompilerPath(const QString& compilerPath, const QString& args = QString());

    //! Associate a dialogue node with a script file
    bool associateNodeWithScript(const QString& nodeId, const QString& scriptPath, const QString& description = QString());

    //! Browse for and load a script file
    bool browseScriptFile(QString& filePath, const QString& filter = QString());

    //! Compile a script file using the configured compiler
    CompilationResult compileScript(const QString& scriptPath, const QString& outputPath = QString());

    //! Detect missing script references in a dialogue model
    QVector<QString> detectMissingReferences(DialogueModel* model);

private:
    QString m_fo2Dir;          //!< Fallout 2 mod directory
    QString m_compilerPath;    //!< Script compiler executable path
    QString m_compilerArgs;    //!< Compiler command-line arguments
};

} // namespace Fallout2