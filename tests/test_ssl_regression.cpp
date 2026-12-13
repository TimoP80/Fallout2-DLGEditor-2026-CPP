// Headless regression check for the .ssl export against the Pascal tool.
//
// Each pair in tests/data/pascal_ssl is one .fmf dialogue file of the Fan Made
// Fallout Dialogue Tool and the .ssl file that the Pascal tool writes for it.
// The check imports the .fmf file, exports .ssl and compares the node
// procedures with the Pascal output:
//   - the same nodes
//   - the same message call (Reply, or NMessage for a node without options)
//   - the same player options in the same order
//   - the same reaction function (GOption, NOption, BOption)
//   - the same target node of each option
//   - the same entry node in talk_p_proc
//   - every option target is a procedure of the export (a node or a skill check)
//
// The check also covers float nodes: their procedures must be in both files.
//
// The message IDs are not compared: the two tools number their messages
// differently, and the IDs only have to be unique and in step with the .msg file.
//
// The reference files come from these folders:
//   D:\CodeProjects\FMFDLGTool\dialogue        .fmf input files
//   D:\CodeProjects\FMFDLGTool\script_output   Pascal .ssl output files
//
// Build and run it with:
//   cmake --build build --target test-ssl-regression
//   build\test-ssl-regression.exe
// The folder of the test data can also be given as argv[1].

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QSharedPointer>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include "core/model/dialogue_model.h"
#include "fallout2/fallout2_compat.h"
#include "fallout2/fmf_import.h"

using namespace Fallout2;

namespace {

QString readFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QFile::ReadOnly | QFile::Text)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

//! One call of a node procedure: a reply or a player option
struct Call
{
    QChar function;   //!< 'G', 'N' or 'B' for GOption, NOption, BOption
    QString target;   //!< Target of the option call
};

//! The body of one node procedure
struct Procedure
{
    QString name;
    bool hasReply{false};
    QString messageFunction;   //!< "Reply" or "NMessage"
    QVector<Call> options;
};

//! Split "a,b,c" at the commas that are not inside parentheses
QStringList splitArguments(const QString& text)
{
    QStringList parts;
    QString current;
    int depth = 0;
    for (const QChar& c : text) {
        if (c == QChar('(')) {
            ++depth;
        } else if (c == QChar(')')) {
            --depth;
        }
        if (c == QChar(',') && depth == 0) {
            parts << current;
            current.clear();
        } else {
            current.append(c);
        }
    }
    parts << current;
    return parts;
}

/*!
 * Reads the node procedures of an .ssl file.
 *
 * Both tools write the node procedures after the last "DESIGN TOOL STARTS HERE"
 * line of the template. A procedure starts with "procedure Name" and its body
 * ends at a line with "end". Comment lines are left out, so the option comments
 * of the editor do not look like calls.
 */
QVector<Procedure> parseProcedures(const QString& text)
{
    QVector<Procedure> list;

    const int marker = text.lastIndexOf(QStringLiteral("DESIGN TOOL STARTS HERE"));
    if (marker < 0) {
        return list;
    }

    QString section = text.mid(marker);
    section.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));

    const QRegularExpression startExpression(QStringLiteral("^procedure\\s+([A-Za-z_][A-Za-z0-9_]*)$"));
    const QRegularExpression callExpression(
        QStringLiteral("\\b(Reply|NMessage|GOption|NOption|BOption)\\("));

    Procedure current;
    QString body;
    bool inHeader = false;   // a "procedure Name" line was read, the body has not started
    bool inBody = false;

    const auto finish = [&]() {
        int position = 0;
        while (position < body.size()) {
            const QRegularExpressionMatch match = callExpression.match(body, position);
            if (!match.hasMatch()) {
                break;
            }
            const QString name = match.captured(1);

            // Take the arguments between the balanced parentheses, so a text built
            // with mstr(562)+dude_name is one argument and not two.
            const int open = match.capturedEnd() - 1;
            int depth = 0;
            int close = -1;
            for (int i = open; i < body.size(); ++i) {
                if (body.at(i) == QChar('(')) {
                    ++depth;
                } else if (body.at(i) == QChar(')')) {
                    --depth;
                    if (depth == 0) {
                        close = i;
                        break;
                    }
                }
            }
            const QString arguments = close > open ? body.mid(open + 1, close - open - 1) : QString();
            position = close > open ? close + 1 : match.capturedEnd();

            if (name == QStringLiteral("Reply") || name == QStringLiteral("NMessage")) {
                current.hasReply = true;
                current.messageFunction = name;
                continue;
            }
            const QStringList parts = splitArguments(arguments);
            Call call;
            call.function = name.at(0);
            call.target = parts.size() > 1 ? parts.at(1).trimmed() : QString();
            current.options.append(call);
        }
        list.append(current);
        inHeader = false;
        inBody = false;
        body.clear();
    };

    const QStringList lines = section.split(QChar('\n'));
    for (const QString& rawLine : lines) {
        const QString line = rawLine.trimmed();

        if (!inHeader && !inBody) {
            const QRegularExpressionMatch match = startExpression.match(line);
            if (match.hasMatch()) {
                current = Procedure();
                current.name = match.captured(1);
                inHeader = true;
            }
            continue;
        }

        if (inHeader) {
            if (line == QStringLiteral("begin")) {
                inHeader = false;
                inBody = true;
            }
            continue;
        }

        if (line == QStringLiteral("end")) {
            finish();
            continue;
        }
        if (line.startsWith(QStringLiteral("//")) || line.isEmpty()) {
            continue;
        }
        body += line;
        body += QChar('\n');
    }

    if (inBody) {
        finish();
    }
    return list;
}

/*!
 * Name of a node procedure without the "Node" prefix that the editor adds.
 *
 * The editor keeps the name of the .fmf node ("Switcher") as the node ID and
 * writes "NodeSwitcher" as the procedure name. The Pascal tool writes
 * "Switcher". Names that already start with a digit, like "Node001", stay as
 * they are, so a node with such a name matches on both sides.
 */
QString nodeKey(const QString& name)
{
    if (name == QStringLiteral("Node998") || name == QStringLiteral("Node999")) {
        return name;
    }
    if (name.startsWith(QStringLiteral("Node")) && name.size() > 4) {
        const QString rest = name.mid(4);
        if (!rest.at(0).isDigit()) {
            return rest;
        }
        // Node001 and Node1 name the same node: the leading zeros do not count
        bool digits = true;
        for (const QChar& c : rest) {
            if (!c.isDigit()) {
                digits = false;
            }
        }
        if (digits) {
            return QStringLiteral("Node") + QString::number(rest.toLongLong());
        }
    }
    return name;
}

//! Every procedure name of the whole file, also the ones before the design section
QSet<QString> allProcedureNames(const QString& text)
{
    QSet<QString> names;
    const QRegularExpression expression(
        QStringLiteral("(?m)^procedure\\s+([A-Za-z_][A-Za-z0-9_]*)"));
    auto match = expression.globalMatch(text);
    while (match.hasNext()) {
        names.insert(match.next().captured(1).toLower());
    }
    return names;
}

//! The node that talk_p_proc calls, or an empty string when it calls none
QString entryNode(const QString& text)
{
    const int start = text.indexOf(QStringLiteral("procedure talk_p_proc begin"));
    if (start < 0) {
        return QString();
    }
    const int end = text.indexOf(QStringLiteral("\nend"), start);
    if (end < 0) {
        return QString();
    }
    const QString body = text.mid(start, end - start);
    const QRegularExpressionMatch match =
        QRegularExpression(QStringLiteral("\\bcall\\s+([A-Za-z_][A-Za-z0-9_]*);")).match(body);
    return match.hasMatch() ? match.captured(1) : QString();
}

} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);

    int failures = 0;
    const auto check = [&failures](bool ok, const QString& what) {
        if (!ok) {
            qWarning().noquote() << "FAIL:" << what;
            ++failures;
        }
    };

    const QString dataFolder = argc > 1 ? QString::fromLocal8Bit(argv[1])
                                        : QStringLiteral(TEST_DATA_DIR);
    QDir folder(dataFolder);

    QStringList references = folder.entryList({QStringLiteral("*.ssl")}, QDir::Files, QDir::Name);
    check(folder.exists(), QString("the test data folder is there: %1").arg(dataFolder));
    check(!references.isEmpty(), QString("the test data folder has .ssl files: %1").arg(dataFolder));
    if (references.isEmpty()) {
        qWarning() << failures << "check(s) failed.";
        return 1;
    }

    QTemporaryDir outputFolder;
    check(outputFolder.isValid(), "a temporary folder is ready");

    int nodesCompared = 0;
    int optionsCompared = 0;

    for (const QString& referenceName : references) {
        const QString baseName = QFileInfo(referenceName).completeBaseName();
        const QString fmfPath = folder.filePath(baseName + QStringLiteral(".fmf"));
        const QString referencePath = folder.filePath(referenceName);
        const QString prefix = baseName + QStringLiteral(".ssl:");

        check(QFileInfo::exists(fmfPath),
              QString("%1 the .fmf input file is next to the reference").arg(prefix));
        if (!QFileInfo::exists(fmfPath)) {
            continue;
        }

        // Import the .fmf file and export it as .ssl
        DialogueModel model;
        FmfImporter importer;
        const FmfImportResult imported = importer.importFile(&model, fmfPath);
        check(imported.success, QString("%1 the .fmf file is imported").arg(prefix));
        if (!imported.success) {
            qWarning().noquote() << "     " << imported.error;
            continue;
        }

        Fallout2Compat compat;
        const QString exportPath = outputFolder.filePath(baseName + QStringLiteral(".ssl"));
        const ExportResult exported = compat.exportSsl(&model, exportPath);
        check(exported.success, QString("%1 the .ssl export succeeds").arg(prefix));
        if (!exported.success) {
            qWarning().noquote() << "     " << exported.error;
            continue;
        }

        const QString referenceText = readFile(referencePath);
        const QString exportedText = readFile(exportPath);
        check(!referenceText.isEmpty(), QString("%1 the reference file has content").arg(prefix));
        check(!exportedText.isEmpty(), QString("%1 the exported file has content").arg(prefix));

        const QVector<Procedure> referenceList = parseProcedures(referenceText);
        const QVector<Procedure> exportedList = parseProcedures(exportedText);

        // Index the procedures of both files by their node name
        QHash<QString, Procedure> referenceNodes;
        for (const Procedure& procedure : referenceList) {
            referenceNodes.insert(nodeKey(procedure.name), procedure);
        }
        QHash<QString, Procedure> exportedNodes;
        for (const Procedure& procedure : exportedList) {
            exportedNodes.insert(nodeKey(procedure.name), procedure);
        }

        check(referenceNodes.size() == referenceList.size(),
              QString("%1 the reference has no duplicate node names").arg(prefix));
        check(exportedNodes.size() == exportedList.size(),
              QString("%1 the export has no duplicate node names").arg(prefix));

        // Same nodes
        check(exportedNodes.size() == referenceNodes.size(),
              QString("%1 the node count is %2, the Pascal tool wrote %3")
                  .arg(prefix).arg(exportedNodes.size()).arg(referenceNodes.size()));

        QStringList missing;
        for (auto it = referenceNodes.constBegin(); it != referenceNodes.constEnd(); ++it) {
            if (!exportedNodes.contains(it.key())) {
                missing << it.key();
            }
        }
        missing.sort();
        check(missing.isEmpty(),
              QString("%1 every Pascal node is exported, missing: %2")
                  .arg(prefix, missing.join(QStringLiteral(", "))));
        nodesCompared += referenceNodes.size();

        // Same reply, options and targets in every node
        int fileOptions = 0;
        for (auto it = referenceNodes.constBegin(); it != referenceNodes.constEnd(); ++it) {
            const QString key = it.key();
            const Procedure& expected = it.value();
            if (!exportedNodes.contains(key)) {
                continue;
            }
            const Procedure& actual = exportedNodes.value(key);
            const QString where = prefix + QLatin1Char(' ') + key;

            check(actual.name.compare(expected.name, Qt::CaseInsensitive) == 0
                      || nodeKey(actual.name) == key,
                  QString("%1 the procedure name matches").arg(where));
            check(actual.hasReply == expected.hasReply,
                  QString("%1 the reply matches: exported %2, Pascal %3")
                      .arg(where, actual.hasReply ? QStringLiteral("yes") : QStringLiteral("no"),
                           expected.hasReply ? QStringLiteral("yes") : QStringLiteral("no")));
            if (actual.hasReply && expected.hasReply) {
                check(actual.messageFunction == expected.messageFunction,
                      QString("%1 uses %2, Pascal wrote %3")
                          .arg(where, actual.messageFunction, expected.messageFunction));
            }
            check(actual.options.size() == expected.options.size(),
                  QString("%1 the option count is %2, Pascal wrote %3")
                      .arg(where).arg(actual.options.size()).arg(expected.options.size()));

            const int count = qMin(actual.options.size(), expected.options.size());
            for (int i = 0; i < count; ++i) {
                const Call& want = expected.options.at(i);
                const Call& have = actual.options.at(i);
                check(have.function == want.function,
                      QString("%1 option %2 uses %3Option, Pascal wrote %4Option")
                          .arg(where).arg(i + 1).arg(have.function).arg(want.function));
                check(nodeKey(have.target) == nodeKey(want.target),
                      QString("%1 option %2 goes to %3, Pascal wrote %4")
                          .arg(where).arg(i + 1).arg(have.target, want.target));
                ++optionsCompared;
            }
            fileOptions += expected.options.size();
        }

        // Every option target must be a procedure: a node or a skill check
        const QSet<QString> exportedProcedures = allProcedureNames(exportedText);
        for (const Procedure& procedure : exportedList) {
            for (const Call& call : procedure.options) {
                if (call.target.isEmpty()) {
                    continue;
                }
                check(exportedProcedures.contains(call.target.toLower()),
                      QString("%1 target %2 has no procedure in the export")
                          .arg(prefix, call.target));
            }
        }

        // Same entry node in talk_p_proc
        const QString referenceEntry = entryNode(referenceText);
        const QString exportedEntry = entryNode(exportedText);
        if (!referenceEntry.isEmpty() || !exportedEntry.isEmpty()) {
            check(nodeKey(exportedEntry) == nodeKey(referenceEntry),
                  QString("%1 talk_p_proc calls %2, Pascal wrote %3")
                      .arg(prefix, exportedEntry, referenceEntry));
        }

        qInfo().noquote() << QString("checked %1: %2 node(s), %3 option(s)")
                                 .arg(referenceName).arg(referenceNodes.size()).arg(fileOptions);
    }

    qInfo().noquote() << QString("Compared %1 node(s) and %2 option(s) with the Pascal output.")
                             .arg(nodesCompared).arg(optionsCompared);

    if (failures == 0) {
        qInfo("ALL SSL REGRESSION CHECKS PASSED");
        return 0;
    }
    qWarning() << failures << "check(s) failed.";
    return 1;
}
