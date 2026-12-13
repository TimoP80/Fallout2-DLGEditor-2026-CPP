// JSON Dialogue: writes the open dialogue to a JSON file and reads it back.
// The plugin implements two interfaces: IDialogueExporter and IDialogueImporter.
// The JSON code is small and belongs to this example; a real plugin can use a
// library instead.

#define F2_PLUGIN_EXPORTS
#include "f2_plugin_api.h"

#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

f2::Metadata pluginMetadata()
{
    f2::Metadata metadata;
    metadata.id = "org.codebuff.modtools.json_io";
    metadata.name = "JSON Dialogue";
    metadata.author = "Codebuff ModTools";
    metadata.version = "1.0.0";
    metadata.description = "Exports the dialogue to a JSON file and imports it again.";
    metadata.category = f2::Category::Exporter;
    metadata.capabilities = f2::CapReadDocument | f2::CapReadFiles | f2::CapWriteFiles
        | f2::CapModifyDocument | f2::CapCreateNodes | f2::CapDeleteNodes;
    return metadata;
}

// ---- a very small JSON value ----

struct Json
{
    enum Type { Null, Bool, Number, String, Array, Object } type{Null};
    bool boolean{false};
    double number{0};
    std::string text;
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> members;

    const Json* member(const std::string& key) const
    {
        for (const auto& pair : members) {
            if (pair.first == key) {
                return &pair.second;
            }
        }
        return nullptr;
    }

    std::string stringOr(const std::string& key, const std::string& fallback = "") const
    {
        const Json* value = member(key);
        return value && value->type == String ? value->text : fallback;
    }

    double numberOr(const std::string& key, double fallback = 0) const
    {
        const Json* value = member(key);
        return value && value->type == Number ? value->number : fallback;
    }
};

class Parser
{
public:
    explicit Parser(const std::string& text)
        : m_text(text)
    {
    }

    bool parse(Json& out)
    {
        skipSpace();
        if (!parseValue(out)) {
            return false;
        }
        skipSpace();
        return m_pos == m_text.size();
    }

private:
    void skipSpace()
    {
        while (m_pos < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[m_pos]))) {
            ++m_pos;
        }
    }

    bool take(char expected)
    {
        skipSpace();
        if (m_pos >= m_text.size() || m_text[m_pos] != expected) {
            m_error = std::string("Expected '") + expected + "'";
            return false;
        }
        ++m_pos;
        return true;
    }

    bool parseString(std::string& out)
    {
        if (!take('"')) {
            return false;
        }
        out.clear();
        while (m_pos < m_text.size()) {
            const char c = m_text[m_pos++];
            if (c == '"') {
                return true;
            }
            if (c != '\\') {
                out.push_back(c);
                continue;
            }
            if (m_pos >= m_text.size()) {
                return false;
            }
            const char escape = m_text[m_pos++];
            switch (escape) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': m_pos += 4; out.push_back('?'); break; // not needed for this format
            default: return false;
            }
        }
        return false;
    }

    bool parseValue(Json& out)
    {
        skipSpace();
        if (m_pos >= m_text.size()) {
            return false;
        }

        const char c = m_text[m_pos];
        if (c == '{') {
            out.type = Json::Object;
            if (!take('{')) {
                return false;
            }
            skipSpace();
            if (m_pos < m_text.size() && m_text[m_pos] == '}') {
                ++m_pos;
                return true;
            }
            while (true) {
                std::string key;
                if (!parseString(key)) {
                    return false;
                }
                if (!take(':')) {
                    return false;
                }
                Json value;
                if (!parseValue(value)) {
                    return false;
                }
                out.members.emplace_back(key, value);
                skipSpace();
                if (m_pos < m_text.size() && m_text[m_pos] == ',') {
                    ++m_pos;
                    continue;
                }
                return take('}');
            }
        }

        if (c == '[') {
            out.type = Json::Array;
            if (!take('[')) {
                return false;
            }
            skipSpace();
            if (m_pos < m_text.size() && m_text[m_pos] == ']') {
                ++m_pos;
                return true;
            }
            while (true) {
                Json value;
                if (!parseValue(value)) {
                    return false;
                }
                out.items.push_back(value);
                skipSpace();
                if (m_pos < m_text.size() && m_text[m_pos] == ',') {
                    ++m_pos;
                    continue;
                }
                return take(']');
            }
        }

        if (c == '"') {
            out.type = Json::String;
            return parseString(out.text);
        }

        if (m_text.compare(m_pos, 4, "true") == 0) {
            m_pos += 4;
            out.type = Json::Bool;
            out.boolean = true;
            return true;
        }
        if (m_text.compare(m_pos, 5, "false") == 0) {
            m_pos += 5;
            out.type = Json::Bool;
            return true;
        }
        if (m_text.compare(m_pos, 4, "null") == 0) {
            m_pos += 4;
            out.type = Json::Null;
            return true;
        }

        const std::size_t start = m_pos;
        if (m_text[m_pos] == '-') {
            ++m_pos;
        }
        while (m_pos < m_text.size()
               && (std::isdigit(static_cast<unsigned char>(m_text[m_pos]))
                   || m_text[m_pos] == '.' || m_text[m_pos] == 'e' || m_text[m_pos] == 'E'
                   || m_text[m_pos] == '-' || m_text[m_pos] == '+')) {
            ++m_pos;
        }
        if (m_pos == start) {
            return false;
        }
        out.type = Json::Number;
        out.number = std::strtod(m_text.substr(start, m_pos - start).c_str(), nullptr);
        return true;
    }

    std::string m_text;
    std::size_t m_pos{0};
    std::string m_error;
};

std::string escape(const std::string& text)
{
    std::string out;
    out.reserve(text.size() + 8);
    for (const char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: out.push_back(c); break;
        }
    }
    return out;
}

std::string targetName(f2::TargetKind target)
{
    switch (target) {
    case f2::TargetKind::Node: return "node";
    case f2::TargetKind::Combat: return "combat";
    case f2::TargetKind::EndDialogue: break;
    }
    return "end";
}

f2::TargetKind targetFromName(const std::string& name)
{
    if (name == "node") {
        return f2::TargetKind::Node;
    }
    if (name == "combat") {
        return f2::TargetKind::Combat;
    }
    return f2::TargetKind::EndDialogue;
}

std::string reactionName(f2::Reaction reaction)
{
    switch (reaction) {
    case f2::Reaction::Good: return "good";
    case f2::Reaction::Bad: return "bad";
    case f2::Reaction::Neutral: break;
    }
    return "neutral";
}

f2::Reaction reactionFromName(const std::string& name)
{
    if (name == "good") {
        return f2::Reaction::Good;
    }
    if (name == "bad") {
        return f2::Reaction::Bad;
    }
    return f2::Reaction::Neutral;
}

} // namespace

class Plugin : public f2::IDialogueExporter, public f2::IDialogueImporter
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    bool exportFile(const std::string& path, const f2::DialogueDocument& document,
                    f2::ResultSink& sink) override
    {
        std::ofstream file(path);
        if (!file) {
            sink.error("Cannot write the file: " + path);
            return false;
        }

        const f2::ProjectInfo info = document.projectInfo();
        file << "{\n";
        file << "  \"format\": \"vaultscript.dialogue\",\n";
        file << "  \"version\": 1,\n";
        file << "  \"title\": \"" << escape(info.title) << "\",\n";
        file << "  \"entry\": \"" << escape(info.entryNode) << "\",\n";
        file << "  \"nodes\": [\n";

        const std::vector<std::string> ids = document.nodeIds();
        for (std::size_t n = 0; n < ids.size(); ++n) {
            const f2::Node node = document.node(ids.at(n));
            file << "    {\n";
            file << "      \"id\": \"" << escape(node.id) << "\",\n";
            file << "      \"speaker\": \"" << escape(node.speaker) << "\",\n";
            file << "      \"text\": \"" << escape(node.dialogue) << "\",\n";
            file << "      \"comments\": \"" << escape(node.comments) << "\",\n";
            file << "      \"x\": " << node.x << ",\n";
            file << "      \"y\": " << node.y << ",\n";
            file << "      \"options\": [\n";
            for (std::size_t o = 0; o < node.options.size(); ++o) {
                const f2::Option& option = node.options.at(o);
                file << "        { \"text\": \"" << escape(option.text)
                     << "\", \"target\": \"" << targetName(option.target)
                     << "\", \"node\": \"" << escape(option.targetNodeId)
                     << "\", \"reaction\": \"" << reactionName(option.reaction) << "\" }";
                file << (o + 1 < node.options.size() ? ",\n" : "\n");
            }
            file << "      ]\n";
            file << "    }" << (n + 1 < ids.size() ? ",\n" : "\n");
        }

        file << "  ]\n}\n";
        sink.info("Wrote " + std::to_string(ids.size()) + " node(s) to the JSON file.");
        return true;
    }

    bool importFile(const std::string& path, f2::DialogueDocument& document,
                    f2::ResultSink& sink) override
    {
        std::ifstream file(path);
        if (!file) {
            sink.error("Cannot open the file: " + path);
            return false;
        }
        std::stringstream buffer;
        buffer << file.rdbuf();

        Json root;
        Parser parser(buffer.str());
        if (!parser.parse(root) || root.type != Json::Object) {
            sink.error("The file is not valid JSON: " + path);
            return false;
        }
        if (root.stringOr("format") != "vaultscript.dialogue") {
            sink.error("The file is not a VaultScript JSON dialogue.");
            return false;
        }

        // Start from an empty dialogue
        for (const std::string& id : document.nodeIds()) {
            document.deleteNode(id);
        }
        document.setTitle(root.stringOr("title"));

        const Json* nodes = root.member("nodes");
        if (!nodes || nodes->type != Json::Array) {
            sink.error("The file has no node list.");
            return false;
        }

        // Two passes: all nodes first, then the options, so a link to a node
        // that comes later in the file still works.
        std::vector<std::pair<std::string, const Json*>> imported;
        for (const Json& value : nodes->items) {
            if (value.type != Json::Object) {
                continue;
            }
            const std::string id = document.createNode(value.stringOr("id"));
            document.setSpeaker(id, value.stringOr("speaker"));
            document.setDialogue(id, value.stringOr("text"));
            document.setComments(id, value.stringOr("comments"));
            if (value.member("x") && value.member("y")) {
                document.setPosition(id, value.numberOr("x"), value.numberOr("y"));
            }
            imported.emplace_back(id, &value);
        }

        for (const auto& entry : imported) {
            const Json* options = entry.second->member("options");
            if (!options || options->type != Json::Array) {
                continue;
            }
            for (const Json& optionValue : options->items) {
                f2::Option option;
                option.text = optionValue.stringOr("text");
                option.target = targetFromName(optionValue.stringOr("target", "end"));
                option.targetNodeId = optionValue.stringOr("node");
                option.reaction = reactionFromName(optionValue.stringOr("reaction", "neutral"));
                if (!document.addOption(entry.first, option)) {
                    sink.warning("Option skipped on node " + entry.first
                                 + ": the target does not exist.");
                }
            }
        }

        sink.info("Imported " + std::to_string(imported.size()) + " node(s) from the JSON file.");
        return true;
    }
};

F2_PLUGIN_API int f2_plugin_api_version()
{
    return f2::kApiVersion;
}

F2_PLUGIN_API void* f2_plugin_create()
{
    return new Plugin();
}

F2_PLUGIN_API void f2_plugin_destroy(void* plugin)
{
    delete static_cast<f2::IPlugin*>(plugin);
}
