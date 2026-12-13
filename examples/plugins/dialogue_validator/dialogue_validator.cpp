// Dialogue Validator: reports empty text, empty options, missing targets and
// nodes that the entry node cannot reach. It does not change the dialogue.

#define F2_PLUGIN_EXPORTS
#include "f2_plugin_api.h"

#include <map>
#include <string>
#include <vector>

namespace {

f2::Metadata pluginMetadata()
{
    f2::Metadata metadata;
    metadata.id = "org.codebuff.modtools.dialogue_validator";
    metadata.name = "Dialogue Validator";
    metadata.author = "Codebuff ModTools";
    metadata.version = "1.0.0";
    metadata.description = "Checks for duplicate IDs, missing targets and unreachable nodes.";
    metadata.category = f2::Category::Validator;
    metadata.capabilities = f2::CapReadDocument;
    return metadata;
}

} // namespace

class Plugin : public f2::IDialogueValidator
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    bool validate(const f2::DialogueDocument& document, f2::ResultSink& sink) override
    {
        int problems = 0;

        std::map<std::string, int> seenIds;
        for (const std::string& id : document.nodeIds()) {
            ++seenIds[id];
            if (seenIds[id] > 1) {
                sink.error("Duplicate node ID: " + id);
                ++problems;
            }

            const f2::Node node = document.node(id);
            if (node.dialogue.empty()) {
                sink.warning("Node " + id + " has no dialogue text.");
                ++problems;
            }

            for (std::size_t i = 0; i < node.options.size(); ++i) {
                const f2::Option& option = node.options.at(i);
                if (option.text.empty()) {
                    sink.warning("Node " + id + " option " + std::to_string(i + 1)
                                 + " has no text.");
                    ++problems;
                }
                if (option.target == f2::TargetKind::Node && !document.hasNode(option.targetNodeId)) {
                    sink.error("Node " + id + " option " + std::to_string(i + 1)
                               + " points at the missing node " + option.targetNodeId + ".");
                    ++problems;
                }
            }
        }

        // Reachability from the entry node
        std::map<std::string, bool> reached;
        std::vector<std::string> queue;
        const std::string entry = document.entryNode();
        if (!entry.empty()) {
            reached[entry] = true;
            queue.push_back(entry);
        }
        for (std::size_t i = 0; i < queue.size(); ++i) {
            for (const std::string& target : document.connections(queue.at(i))) {
                if (reached.find(target) == reached.end()) {
                    reached[target] = true;
                    queue.push_back(target);
                }
            }
        }
        for (const std::string& id : document.nodeIds()) {
            if (reached.find(id) == reached.end()) {
                sink.warning("Node " + id + " is not reachable from the entry node.");
                ++problems;
            }
        }

        sink.info(std::to_string(problems) + " problem(s) found.");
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
