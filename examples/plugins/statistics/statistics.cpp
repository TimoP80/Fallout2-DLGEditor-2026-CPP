// Dialogue Statistics: reports node counts, branch lengths and option kinds.
// A workflow plugin reads the dialogue and writes a report. It does not change
// the dialogue.

#define F2_PLUGIN_EXPORTS
#include "f2_plugin_api.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace {

f2::Metadata pluginMetadata()
{
    f2::Metadata metadata;
    metadata.id = "org.codebuff.modtools.statistics";
    metadata.name = "Dialogue Statistics";
    metadata.author = "Codebuff ModTools";
    metadata.version = "1.0.0";
    metadata.description = "Reports node counts, the longest branch, reachable nodes and the option kinds.";
    metadata.category = f2::Category::Workflow;
    metadata.capabilities = f2::CapReadDocument;
    return metadata;
}

} // namespace

class Plugin : public f2::IWorkflowPlugin
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    bool run(f2::DialogueDocument& document, f2::ResultSink& sink) override
    {
        const f2::ProjectInfo info = document.projectInfo();
        sink.info("Nodes: " + std::to_string(info.nodeCount));
        sink.info("Options: " + std::to_string(info.optionCount));
        sink.info("Entry node: " + info.entryNode);

        // Branch length: the longest link path from the entry node
        std::map<std::string, int> depth;
        std::vector<std::string> queue;
        if (!info.entryNode.empty()) {
            depth[info.entryNode] = 0;
            queue.push_back(info.entryNode);
        }
        for (std::size_t i = 0; i < queue.size(); ++i) {
            const std::string id = queue.at(i);
            for (const std::string& target : document.connections(id)) {
                if (depth.find(target) == depth.end()) {
                    depth[target] = depth[id] + 1;
                    queue.push_back(target);
                }
            }
        }

        int longest = 0;
        for (const auto& pair : depth) {
            longest = std::max(longest, pair.second);
        }
        sink.info("Longest branch: " + std::to_string(longest) + " link(s).");
        sink.info("Nodes that the entry node can reach: " + std::to_string(depth.size())
                  + " of " + std::to_string(info.nodeCount) + ".");

        int endings = 0;
        int combat = 0;
        int nodeLinks = 0;
        int good = 0;
        int neutral = 0;
        int bad = 0;

        for (const std::string& id : document.nodeIds()) {
            const f2::Node node = document.node(id);
            for (const f2::Option& option : node.options) {
                switch (option.target) {
                case f2::TargetKind::EndDialogue: ++endings; break;
                case f2::TargetKind::Combat: ++combat; break;
                case f2::TargetKind::Node: ++nodeLinks; break;
                }
                switch (option.reaction) {
                case f2::Reaction::Good: ++good; break;
                case f2::Reaction::Neutral: ++neutral; break;
                case f2::Reaction::Bad: ++bad; break;
                }
            }
        }

        sink.info("Options that end the dialogue: " + std::to_string(endings));
        sink.info("Options that start combat: " + std::to_string(combat));
        sink.info("Options that go to a node: " + std::to_string(nodeLinks));
        sink.info("Reactions: " + std::to_string(good) + " good, "
                  + std::to_string(neutral) + " neutral, " + std::to_string(bad) + " bad.");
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
