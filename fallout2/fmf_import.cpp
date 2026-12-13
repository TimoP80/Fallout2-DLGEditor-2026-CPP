#include "fallout2/fmf_import.h"

#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QSharedPointer>

#include "core/model/node.h"

namespace Fallout2 {

namespace {

//! One option as read from the file
struct OptionData
{
    QString text;
    QString link;
    QString notes;
    QString conditions;
    QStringList requirements;
};

//! One node as read from the file
struct NodeData
{
    QString name;
    QString notes;
    QString npcText;
    QString femaleText;
    QStringList extras;
    QVector<OptionData> options;
};

//! A whole .fmf file in plain data
struct DialogueData
{
    QString npcName;
    QString location;
    QString description;
    QString unknownDesc;
    QString knownDesc;
    QString detailedDesc;
    QVector<NodeData> nodes;
};

//! One token of the .fmf text
struct Token
{
    enum Type { End, Word, String, Punct };

    Type type{End};
    QString text;
};

//! Splits .fmf text into words, strings and punctuation
class Lexer
{
public:
    explicit Lexer(const QString& source)
        : m_source(source)
    {
    }

    const Token& peek()
    {
        if (!m_hasPeek) {
            m_peek = read();
            m_hasPeek = true;
        }
        return m_peek;
    }

    Token take()
    {
        peek();
        m_hasPeek = false;
        return m_peek;
    }

    bool hadError() const { return !m_error.isEmpty(); }
    QString error() const { return m_error; }

private:
    void skipTrivia()
    {
        while (m_pos < m_source.size()) {
            const QChar c = m_source.at(m_pos);
            if (c.isSpace()) {
                ++m_pos;
                continue;
            }
            if (c == QChar('/') && m_pos + 1 < m_source.size()
                && m_source.at(m_pos + 1) == QChar('*')) {
                m_pos += 2;
                int depth = 1;
                while (m_pos < m_source.size() && depth > 0) {
                    if (m_source.at(m_pos) == QChar('/')
                        && m_pos + 1 < m_source.size()
                        && m_source.at(m_pos + 1) == QChar('*')) {
                        ++depth;
                        m_pos += 2;
                    } else if (m_source.at(m_pos) == QChar('*')
                               && m_pos + 1 < m_source.size()
                               && m_source.at(m_pos + 1) == QChar('/')) {
                        --depth;
                        m_pos += 2;
                    } else {
                        ++m_pos;
                    }
                }
                continue;
            }
            if (c == QChar('/') && m_pos + 1 < m_source.size()
                && m_source.at(m_pos + 1) == QChar('/')) {
                while (m_pos < m_source.size() && m_source.at(m_pos) != QChar('\n')) {
                    ++m_pos;
                }
                continue;
            }
            break;
        }
    }

    static bool isPunct(QChar c)
    {
        return c == QChar('{') || c == QChar('}') || c == QChar(',')
            || c == QChar('=') || c == QChar('<') || c == QChar('>')
            || c == QChar('!');
    }

    Token read()
    {
        skipTrivia();

        Token token;
        if (m_pos >= m_source.size()) {
            token.type = Token::End;
            return token;
        }

        const QChar c = m_source.at(m_pos);

        if (c == QChar('"')) {
            ++m_pos;
            QString value;
            while (m_pos < m_source.size()) {
                const QChar ch = m_source.at(m_pos);
                if (ch == QChar('\\') && m_pos + 1 < m_source.size()) {
                    const QChar next = m_source.at(m_pos + 1);
                    if (next == QChar('"')) {
                        value.append(QChar('"'));
                        m_pos += 2;
                        continue;
                    }
                    if (next == QChar('t')) {
                        value.append(QChar('\t'));
                        m_pos += 2;
                        continue;
                    }
                    if (next == QChar('n')) {
                        value.append(QStringLiteral("\r\n"));
                        m_pos += 2;
                        continue;
                    }
                    value.append(ch);
                    ++m_pos;
                    continue;
                }
                if (ch == QChar('"')) {
                    ++m_pos;
                    token.type = Token::String;
                    token.text = value;
                    return token;
                }
                value.append(ch);
                ++m_pos;
            }
            m_error = QStringLiteral("Unterminated text string.");
            token.type = Token::String;
            token.text = value;
            return token;
        }

        if (isPunct(c)) {
            token.type = Token::Punct;
            token.text = QString(c);
            ++m_pos;
            // Keep two-character operators such as >= together
            if ((c == QChar('=') || c == QChar('<') || c == QChar('>') || c == QChar('!'))
                && m_pos < m_source.size() && m_source.at(m_pos) == QChar('=')) {
                token.text.append(QChar('='));
                ++m_pos;
            }
            return token;
        }

        QString word;
        while (m_pos < m_source.size()) {
            const QChar ch = m_source.at(m_pos);
            if (ch.isSpace() || ch == QChar('"') || isPunct(ch)) {
                break;
            }
            if (ch == QChar('/') && m_pos + 1 < m_source.size()
                && m_source.at(m_pos + 1) == QChar('*')) {
                break;
            }
            word.append(ch);
            ++m_pos;
        }

        if (word.isEmpty()) {
            // Never let an unknown character stop the reader
            ++m_pos;
            return read();
        }

        token.type = Token::Word;
        token.text = word;
        return token;
    }

    QString m_source;
    int m_pos{0};
    bool m_hasPeek{false};
    Token m_peek;
    QString m_error;
};

//! Reads the .fmf grammar into plain data
class Parser
{
public:
    Parser(const QString& source, DialogueData& data)
        : m_lexer(source)
        , m_data(data)
    {
    }

    bool parse()
    {
        while (true) {
            const Token& token = m_lexer.peek();
            if (token.type == Token::End) {
                break;
            }
            if (token.type != Token::Word) {
                m_lexer.take();
                continue;
            }

            const QString key = token.text.toLower();
            if (key == QStringLiteral("node")) {
                parseNode();
            } else if (key == QStringLiteral("npcname")) {
                m_lexer.take();
                m_data.npcName = takeString(key);
            } else if (key == QStringLiteral("location")) {
                m_lexer.take();
                m_data.location = takeString(key);
            } else if (key == QStringLiteral("description")) {
                m_lexer.take();
                m_data.description = takeString(key);
            } else if (key == QStringLiteral("unknown_desc")) {
                m_lexer.take();
                m_data.unknownDesc = takeString(key);
            } else if (key == QStringLiteral("known_desc")) {
                m_lexer.take();
                m_data.knownDesc = takeString(key);
            } else if (key == QStringLiteral("detailed_desc")) {
                m_lexer.take();
                m_data.detailedDesc = takeString(key);
            } else {
                m_lexer.take();
                m_warnings << QStringLiteral("Skipped section '%1'; it is not imported.").arg(token.text);
                skipToNextSection();
            }

            if (m_lexer.hadError()) {
                return false;
            }
        }
        return true;
    }

    QString error() const { return m_lexer.error(); }
    QStringList warnings() const { return m_warnings; }

private:
    static bool isTopLevelWord(const QString& word)
    {
        const QString key = word.toLower();
        return key == QStringLiteral("node")
            || key == QStringLiteral("npcname")
            || key == QStringLiteral("location")
            || key == QStringLiteral("description")
            || key == QStringLiteral("unknown_desc")
            || key == QStringLiteral("known_desc")
            || key == QStringLiteral("detailed_desc");
    }

    //! Drop tokens until the next top-level keyword at brace depth 0
    void skipToNextSection()
    {
        int depth = 0;
        while (true) {
            const Token& token = m_lexer.peek();
            if (token.type == Token::End) {
                return;
            }
            if (depth == 0 && token.type == Token::Word && isTopLevelWord(token.text)) {
                return;
            }

            const Token taken = m_lexer.take();
            if (taken.type == Token::Punct) {
                if (taken.text == QStringLiteral("{")) {
                    ++depth;
                } else if (taken.text == QStringLiteral("}") && depth > 0) {
                    --depth;
                }
            }
        }
    }

    QString takeString(const QString& key)
    {
        if (m_lexer.peek().type == Token::String) {
            const Token token = m_lexer.take();
            return token.text;
        }
        m_warnings << QStringLiteral("'%1' has no text value.").arg(key);
        return QString();
    }

    bool isWord(const QString& word)
    {
        const Token& token = m_lexer.peek();
        return token.type == Token::Word && token.text.toLower() == word;
    }

    bool isPunct(QChar c)
    {
        const Token& token = m_lexer.peek();
        return token.type == Token::Punct && token.text == QString(c);
    }

    //! Read the text inside { }, including nested braces
    QString collectBraced()
    {
        if (!isPunct(QChar('{'))) {
            return QString();
        }
        m_lexer.take();

        QStringList parts;
        int depth = 1;
        while (true) {
            const Token token = m_lexer.take();
            if (token.type == Token::End) {
                return parts.join(QChar(' '));
            }
            if (token.type == Token::Punct) {
                if (token.text == QStringLiteral("{")) {
                    ++depth;
                    parts << token.text;
                    continue;
                }
                if (token.text == QStringLiteral("}")) {
                    --depth;
                    if (depth == 0) {
                        break;
                    }
                    parts << token.text;
                    continue;
                }
            }
            parts << token.text;
        }
        return parts.join(QChar(' ')).trimmed();
    }

    void parseNode()
    {
        m_lexer.take(); // "Node"

        NodeData node;
        if (m_lexer.peek().type == Token::String) {
            node.name = m_lexer.take().text.trimmed();
        } else {
            m_warnings << QStringLiteral("A node has no name; a new ID is generated.");
        }

        // Attributes before the body: notes, is_wtg, skill checks, custom code
        while (true) {
            const Token& token = m_lexer.peek();
            if (token.type == Token::End) {
                m_warnings << QStringLiteral("Unexpected end of file inside node %1.").arg(node.name);
                m_data.nodes.append(node);
                return;
            }
            if (token.type == Token::Punct && token.text == QStringLiteral("{")) {
                break;
            }
            if (token.type != Token::Word) {
                m_lexer.take();
                continue;
            }

            const QString key = token.text.toLower();
            m_lexer.take();

            if (key == QStringLiteral("notes")) {
                node.notes = takeString(key);
            } else if (key == QStringLiteral("is_wtg")) {
                if (isPunct(QChar('='))) {
                    m_lexer.take();
                }
                if (m_lexer.peek().type == Token::Word) {
                    m_lexer.take();
                }
            } else if (key == QStringLiteral("define_skill_checks")) {
                QString checkName;
                if (m_lexer.peek().type == Token::Word) {
                    checkName = m_lexer.take().text;
                }
                const QString body = collectBraced();
                if (!body.isEmpty()) {
                    node.extras << QStringLiteral("Skill check %1: %2").arg(checkName, body);
                }
            } else if (key == QStringLiteral("insert_custom_codes")) {
                const QString body = collectBraced();
                if (!body.isEmpty()) {
                    node.extras << QStringLiteral("Custom code: %1").arg(body);
                }
            }
        }

        m_lexer.take(); // "{"

        if (isWord(QStringLiteral("npctext"))) {
            m_lexer.take();
            node.npcText = takeString(QStringLiteral("NPCText"));
        }
        if (isWord(QStringLiteral("npcfemaletext"))) {
            m_lexer.take();
            node.femaleText = takeString(QStringLiteral("NPCFemaleText"));
        }
        if (isWord(QStringLiteral("options"))) {
            m_lexer.take();
            if (isPunct(QChar('{'))) {
                m_lexer.take();
                parseOptions(node);
            }
        }

        if (isPunct(QChar('}'))) {
            m_lexer.take();
        }

        m_data.nodes.append(node);
    }

    void parseOptions(NodeData& node)
    {
        OptionData option;

        while (true) {
            const Token& token = m_lexer.peek();
            if (token.type == Token::End) {
                m_warnings << QStringLiteral("Unexpected end of file in the options of node %1.").arg(node.name);
                return;
            }
            if (token.type == Token::Punct && token.text == QStringLiteral("}")) {
                m_lexer.take();
                break;
            }

            if (token.type == Token::Word) {
                const QString rawKey = token.text;
                const QString key = rawKey.toLower();

                if (key == QStringLiteral("playertext")) {
                    m_lexer.take();
                    option.text = takeString(key);

                    if (isWord(QStringLiteral("linkto"))) {
                        m_lexer.take();
                        option.link = takeString(QStringLiteral("linkto")).trimmed();
                    } else {
                        m_warnings << QStringLiteral("Node %1 has an option without 'linkto'.").arg(node.name);
                    }

                    if (isWord(QStringLiteral("conditions"))) {
                        m_lexer.take();
                        option.conditions = collectBraced();
                    }
                    if (isWord(QStringLiteral("notes"))) {
                        m_lexer.take();
                        option.notes = takeString(key);
                    }

                    node.options.append(option);
                    option = OptionData();
                    continue;
                }

                if (key == QStringLiteral("int") || key == QStringLiteral("linkflags")
                    || key == QStringLiteral("reaction") || key == QStringLiteral("gender")) {
                    m_lexer.take();
                    if (isPunct(QChar('='))) {
                        m_lexer.take();
                    }
                    const Token value = m_lexer.take();
                    if (value.type == Token::Word || value.type == Token::String) {
                        option.requirements << QStringLiteral("%1=%2").arg(rawKey, value.text);
                    } else {
                        m_warnings << QStringLiteral("Node %1 has an option attribute '%2' without a value.")
                                          .arg(node.name, key);
                    }
                    continue;
                }
            }

            // Unknown token: skip it so the reader always moves forward
            m_lexer.take();
        }
    }

    Lexer m_lexer;
    DialogueData& m_data;
    QStringList m_warnings;
};

//! Add option notes and requirements to the node comments
QString buildComments(const NodeData& node)
{
    QStringList parts;
    if (!node.notes.trimmed().isEmpty()) {
        parts << node.notes.trimmed();
    }
    if (!node.femaleText.trimmed().isEmpty()) {
        parts << QStringLiteral("Female NPC text: %1").arg(node.femaleText.trimmed());
    }
    for (const QString& extra : node.extras) {
        parts << extra;
    }

    for (int i = 0; i < node.options.size(); ++i) {
        const OptionData& option = node.options.at(i);
        if (option.notes.trimmed().isEmpty() && option.requirements.isEmpty()
            && option.conditions.isEmpty()) {
            continue;
        }

        QStringList details;
        details << option.requirements;
        if (!option.conditions.isEmpty()) {
            details << QStringLiteral("conditions { %1 }").arg(option.conditions);
        }
        if (!option.notes.trimmed().isEmpty()) {
            details << option.notes.trimmed();
        }
        parts << QStringLiteral("Option %1: %2").arg(i + 1).arg(details.join(QStringLiteral("; ")));
    }

    return parts.join(QChar('\n'));
}

} // namespace

FmfImportResult FmfImporter::importFile(DialogueModel* model, const QString& filePath) const
{
    FmfImportResult result;

    // Read the raw bytes: text mode would change CRLF bytes inside UTF-16 files
    QFile file(filePath);
    if (!file.open(QFile::ReadOnly)) {
        result.error = QStringLiteral("Cannot open %1: %2").arg(filePath, file.errorString());
        return result;
    }

    const QByteArray bytes = file.readAll();
    file.close();

    // Most FMF files are Windows ANSI text. Some editors save UTF-16.
    QString text;
    if (bytes.size() >= 2 && uchar(bytes.at(0)) == 0xFF && uchar(bytes.at(1)) == 0xFE) {
        const int count = (bytes.size() - 2) / 2;
        text.reserve(count);
        for (int i = 0; i < count; ++i) {
            const int lo = uchar(bytes.at(2 + i * 2));
            const int hi = uchar(bytes.at(3 + i * 2));
            text.append(QChar(lo | (hi << 8)));
        }
    } else if (bytes.size() >= 2 && uchar(bytes.at(0)) == 0xFE && uchar(bytes.at(1)) == 0xFF) {
        const int count = (bytes.size() - 2) / 2;
        text.reserve(count);
        for (int i = 0; i < count; ++i) {
            const int hi = uchar(bytes.at(2 + i * 2));
            const int lo = uchar(bytes.at(3 + i * 2));
            text.append(QChar(lo | (hi << 8)));
        }
    } else {
        text = QString::fromLocal8Bit(bytes);
    }

    return importText(model, text);
}

FmfImportResult FmfImporter::importText(DialogueModel* model, const QString& text) const
{
    FmfImportResult result;

    if (!model) {
        result.error = QStringLiteral("No dialogue model to fill.");
        return result;
    }

    DialogueData data;
    Parser parser(text, data);
    const bool parsed = parser.parse();
    result.warnings = parser.warnings();

    if (!parser.error().isEmpty()) {
        result.error = parser.error();
        return result;
    }
    if (!parsed) {
        result.error = QStringLiteral("The file could not be read.");
        return result;
    }
    if (data.nodes.isEmpty()) {
        result.error = QStringLiteral(
            "The file has no dialogue nodes. It may contain only float nodes or events.");
        return result;
    }

    model->clear();

    const QString speaker = data.npcName.trimmed().isEmpty()
        ? QStringLiteral("NPC")
        : data.npcName.trimmed();
    if (data.npcName.trimmed().isEmpty()) {
        result.warnings << QStringLiteral("NPCName is empty; 'NPC' is used as the speaker.");
    }
    if (!data.location.trimmed().isEmpty() || !data.description.trimmed().isEmpty()
        || !data.unknownDesc.trimmed().isEmpty() || !data.knownDesc.trimmed().isEmpty()
        || !data.detailedDesc.trimmed().isEmpty()) {
        result.warnings << QStringLiteral("Location and description text was not imported.");
    }

    QSet<QString> seenNames;
    bool storedRequirements = false;
    int optionTotal = 0;

    for (const NodeData& nodeData : data.nodes) {
        if (!nodeData.name.isEmpty() && seenNames.contains(nodeData.name)) {
            result.warnings << QStringLiteral("Duplicate node name '%1'. The editor renames it.")
                                   .arg(nodeData.name);
        }
        seenNames.insert(nodeData.name);

        auto node = QSharedPointer<Node>(new Node(nodeData.name));
        node->setSpeaker(speaker);
        node->setDialogueText(nodeData.npcText);
        node->setComments(buildComments(nodeData));

        for (const OptionData& optionData : nodeData.options) {
            PlayerOption option;
            option.text = optionData.text;

            if (optionData.link.compare(QStringLiteral("done"), Qt::CaseInsensitive) == 0) {
                option.targetType = PlayerOption::TargetType::EndDialogue;
            } else if (optionData.link.compare(QStringLiteral("combat"), Qt::CaseInsensitive) == 0) {
                option.targetType = PlayerOption::TargetType::Combat;
            } else {
                option.targetType = PlayerOption::TargetType::Node;
                option.targetNodeId = optionData.link;
            }

            node->addPlayerOption(option);
            ++optionTotal;

            if (!optionData.requirements.isEmpty() || !optionData.conditions.isEmpty()) {
                storedRequirements = true;
            }
        }

        model->addNode(node);
    }

    // Report links that do not point at any node
    int missingLinks = 0;
    for (const QSharedPointer<Node>& node : model->allNodes()) {
        for (const PlayerOption& option : node->playerOptions()) {
            if (option.targetType != PlayerOption::TargetType::Node) {
                continue;
            }
            if (!model->hasNode(option.targetNodeId)) {
                ++missingLinks;
                if (missingLinks <= 20) {
                    result.warnings << QStringLiteral("Node '%1' links to missing node '%2'.")
                                           .arg(node->id(), option.targetNodeId);
                }
            }
        }
    }
    if (missingLinks > 20) {
        result.warnings << QStringLiteral("%1 more links point to missing nodes.").arg(missingLinks - 20);
    }

    if (storedRequirements) {
        result.warnings << QStringLiteral(
            "INT, gender, reaction and condition checks were copied into node comments.");
    }

    result.nodeCount = model->nodeCount();
    result.optionCount = optionTotal;
    result.success = true;
    return result;
}

} // namespace Fallout2
