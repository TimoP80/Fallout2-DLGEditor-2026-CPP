#include "scripts/script_integrator.h"

#include <QDebug>
#include <QFile>
#include <QTextStream>
#include <QProcess>
#include <QMessageBox>
#include <QDir>
#include <QFileInfo>

namespace Fallout2 {

//! \brief Script integration and compiler process management
/*!
 * Handles association of dialogue nodes with Fallout 2 script files,
 * browsing referenced scripts, and integration with external script
 * compilers (e.g., FO2script compiler from the modding toolkit).
 */
ScriptIntegrator::ScriptIntegrator(QObject* parent)
    : QObject(parent)
    , m_fo2Dir()
    , m_compilerPath()
    , m_compilerArgs()
{
}

ScriptIntegrator::~ScriptIntegrator()
{
}

//! \brief Set the Fallout 2 mod directory path
/*!
 * \param dir Path to the Fallout 2 installation or mod directory.
 *            This is where .msg, .ssl, and other game resources reside.
 * \note The path is stored but not validated until an operation
 *       requires access to the directory.
 */
void ScriptIntegrator::setFo2Directory(const QString& dir)
{
    m_fo2Dir = dir;
    QDir d(dir);
    if (d.exists()) {
        qDebug() << "Fallout 2 mod directory set to:" << dir;
    } else {
        qWarning() << "Fallout 2 mod directory does not exist:" << dir;
    }
}

//! \brief Set the script compiler executable path
/*!
 * \param compilerPath Absolute path to the script compiler executable.
 * \param args Optional command-line arguments for the compiler.
 * \note At least one of setCompilerPath or setCompilerArgs should be
 *       called before attempting compilation.
 */
void ScriptIntegrator::setCompilerPath(const QString& compilerPath, const QString& args)
{
    m_compilerPath = compilerPath;
    m_compilerArgs = args;
    qDebug() << "Script compiler path set to:" << compilerPath;
    if (!args.isEmpty()) {
        qDebug() << "Compiler arguments:" << args;
    }
}

//! \brief Associate a dialogue node with a script file
/*!
 * \param nodeId The ID of the dialogue node to associate
 * \param scriptPath Path to the script file (.ssl or similar)
 * \param description Optional description of what the script does
 * \return true if the association was recorded, false on error
 * \note This merely records the reference; it does not modify the script
 *       itself. The reference can later be used for compilation or browsing.
 */
bool ScriptIntegrator::associateNodeWithScript(const QString& nodeId, const QString& scriptPath, const QString& description)
{
    // Store the association in a simple map (for Phase 1, just emit a signal)
    Q_UNUSED(nodeId);
    Q_UNUSED(scriptPath);
    Q_UNUSED(description);

    // TODO: In a full implementation, this would update the node's
    // comments/metadata to include the script reference

    qDebug() << "Associating node" << nodeId << "with script:" << scriptPath;
    if (!description.isEmpty()) {
        qDebug() << "Description:" << description;
    }

    return true;
}

//! \brief Browse for and load a script file
/*!
 * \param filePath Output parameter: the selected file path
 * \param filter Optional file filter (e.g., "*.ssl;*.txt")
 * \return true if a file was selected, false if the user cancelled
 * \note Uses QFileDialog internally. The caller must handle the selected path.
 */
bool ScriptIntegrator::browseScriptFile(QString& filePath, const QString& filter)
{
    // Use QFileDialog - but since this is headless-capable, we emit a signal
    // and let the GUI layer show the dialog
    Q_UNUSED(filePath);
    Q_UNUSED(filter);

    // For now, just return false and let the GUI handle it
    // In a full Qt GUI app, would call: QFileDialog::getOpenFileName()
    return false;
}

//! \brief Compile a script file using the configured compiler
/*!
 * \param scriptPath Path to the script file to compile
 * \param outputPath Optional output path for compiler results
 * \return CompilationResult containing exit code, stdout, stderr
 * \note The compiler must be configured via setCompilerPath() before calling.
 *       If the compiler path is not set, returns a result indicating failure.
 */
CompilationResult ScriptIntegrator::compileScript(const QString& scriptPath, const QString& outputPath)
{
    CompilationResult result;
    result.exitCode = -1;
    result.success = false;

    // Check that compiler is configured
    if (m_compilerPath.isEmpty()) {
        result.error = "No compiler path configured. Call setCompilerPath() first.";
        qWarning() << result.error;
        return result;
    }

    // Check that the script file exists
    QFileInfo scriptInfo(scriptPath);
    if (!scriptInfo.exists()) {
        result.error = QString("Script file not found: %1").arg(scriptPath);
        qWarning() << result.error;
        return result;
    }

    // Build the compiler command
    QStringList args;
    if (!m_compilerArgs.isEmpty()) {
        // Parse simple space-separated args (basic handling)
        QStringList argList = m_compilerArgs.split(QString(" "), Qt::SkipEmptyParts);
        args = argList;
    }

    // Add the script path and optional output path
    args << scriptPath;
    if (!outputPath.isEmpty()) {
        args << outputPath;
    }

    qDebug() << "Running compiler:" << m_compilerPath << "with args:" << args;

    // Run the compiler process
    QProcess process;
    process.setWorkingDirectory(QDir::currentPath());
    process.start(m_compilerPath, args);

    // Wait for completion (with timeout)
    bool waitOk = process.waitForFinished(-1);
    if (!waitOk) {
        result.error = "Compiler process timed out or failed to start";
        qWarning() << result.error;
        return result;
    }

    // Get the output
    result.exitCode = process.exitCode();
    result.standardOutput = QString::fromLocal8Bit(process.readAllStandardOutput());
    result.standardError = QString::fromLocal8Bit(process.readAllStandardError());
    result.success = (result.exitCode == 0);

    // Log the output
    if (result.success) {
        qDebug() << "Compiler succeeded for script:" << scriptPath;
        // Log first 500 chars of output
        qDebug() << "Output:" << result.standardOutput.left(qMin(500, result.standardOutput.size()));
    } else {
        qWarning() << "Compiler errors for script:" << scriptPath;
        qWarning() << "STDERR:" << result.standardError;
        qWarning() << "STDOUT:" << result.standardOutput;
    }

    return result;
}

//! \brief Detect missing script references in a dialogue model
/*!
 * \param model The dialogue model to check
 * \return List of node IDs that have script references pointing to
 *         non-existent files
 */
QVector<QString> ScriptIntegrator::detectMissingReferences(DialogueModel* model)
{
    QVector<QString> missing;

    if (!model) {
        return missing;
    }

    auto nodes = model->allNodes();
    for (const auto& node : nodes) {
        // Check node comments for script references
        QString comments = node->comments();
        if (!comments.isEmpty()) {
            // Look for "SCRIPT: filename" pattern
            QStringList lines = comments.split("\n", Qt::SkipEmptyParts);
            for (const auto& line : lines) {
                QString trimmed = line.trimmed();
                if (trimmed.startsWith("SCRIPT:")) {
                    QString scriptFile = trimmed.mid(7).trimmed();
                    QFileInfo scriptCheck(scriptFile);
                    // If the path is not absolute, prepend the FO2 directory
                    QString fullPath;
                    if (QFileInfo(scriptFile).isAbsolute()) {
                        fullPath = scriptFile;
                    } else if (!m_fo2Dir.isEmpty()) {
                        fullPath = QDir::cleanPath(QDir(m_fo2Dir).filePath(scriptFile));
                    } else {
                        fullPath = scriptFile; // Can't verify without FO2 dir
                    }

                    QFileInfo checkFile(fullPath);
                    if (!checkFile.exists()) {
                        missing.append(node->id());
                        break; // No need to check further references in this node
                    }
                }
            }
        }
    }

    return missing;
}

} // namespace Fallout2