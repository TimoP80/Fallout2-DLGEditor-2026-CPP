// Dialogue Graph Beautifier: places the nodes of the dialogue in layers.
// The entry node goes to the left, every link moves one layer to the right.
// Built as a v2 plugin (see plugin/f2_plugin_api.h).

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
    metadata.id = "org.codebuff.modtools.beautifier";
    metadata.name = "Dialogue Graph Beautifier";
    metadata.author = "Codebuff ModTools";
    metadata.version = "1.0.0";
    metadata.description = "Places the nodes in layers from the entry node, so the graph is easy to read.";
    metadata.category = f2::Category::Transformer;
    metadata.capabilities = f2::CapReadDocument | f2::CapModifyDocument;
    return metadata;
}

} // namespace

class Plugin : public f2::IDialogueTransformer
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    bool transform(f2::DialogueDocument& document, f2::ResultSink& sink) override
    {
        const std::vector<std::string> ids = document.nodeIds();
        if (ids.empty()) {
            sink.info("The dialogue has no nodes.");
            return true;
        }

        // Breadth-first walk from the entry node
        std::map<std::string, int> depth;
        std::vector<std::string> queue;
        const std::string entry = document.entryNode();
        if (!entry.empty()) {
            depth[entry] = 0;
            queue.push_back(entry);
        }

        for (std::size_t i = 0; i < queue.size(); ++i) {
            const std::string id = queue.at(i);
            const int next = depth[id] + 1;
            for (const std::string& target : document.connections(id)) {
                if (depth.find(target) == depth.end()) {
                    depth[target] = next;
                    queue.push_back(target);
                }
            }
        }

        // Nodes that nothing links to get the last layer
        int maxDepth = 0;
        for (const auto& pair : depth) {
            maxDepth = std::max(maxDepth, pair.second);
        }
        for (const std::string& id : ids) {
            if (depth.find(id) == depth.end()) {
                depth[id] = maxDepth + 1;
            }
        }

        // One row per node in each layer
        std::map<int, int> rowInLayer;
        for (const std::string& id : ids) {
            const int layer = depth[id];
            const int row = rowInLayer[layer]++;
            const double x = 60.0 + layer * 280.0;
            const double y = 60.0 + row * 160.0;
            document.setPosition(id, x, y);
        }

        sink.info("Placed " + std::to_string(ids.size()) + " node(s) in "
                  + std::to_string(maxDepth + 2) + " layer(s).");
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
