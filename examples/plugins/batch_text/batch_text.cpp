// Batch Text Transformer: changes text in the whole dialogue at once.
// It replaces " - " with an em dash and "..." with an ellipsis. Both are
// multi-byte UTF-8 characters, so this example shows byte-safe text work.

#define F2_PLUGIN_EXPORTS
#include "f2_plugin_api.h"

#include <string>

namespace {

f2::Metadata pluginMetadata()
{
    f2::Metadata metadata;
    metadata.id = "org.codebuff.modtools.batch_text";
    metadata.name = "Batch Text Transformer";
    metadata.author = "Codebuff ModTools";
    metadata.version = "1.0.0";
    metadata.description = "Replaces ' - ' with an em dash and '...' with an ellipsis in all text.";
    metadata.category = f2::Category::Transformer;
    metadata.capabilities = f2::CapReadDocument | f2::CapModifyDocument;
    return metadata;
}

std::string replaceAll(std::string text, const std::string& from, const std::string& to)
{
    if (from.empty()) {
        return text;
    }
    std::size_t position = 0;
    while ((position = text.find(from, position)) != std::string::npos) {
        text.replace(position, from.size(), to);
        position += to.size();
    }
    return text;
}

std::string improve(const std::string& text)
{
    // U+2014 EM DASH and U+2026 HORIZONTAL ELLIPSIS in UTF-8
    std::string result = replaceAll(text, " - ", " \xE2\x80\x94 ");
    result = replaceAll(result, "...", "\xE2\x80\xA6");
    return result;
}

} // namespace

class Plugin : public f2::IDialogueTransformer
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    bool transform(f2::DialogueDocument& document, f2::ResultSink& sink) override
    {
        int changed = 0;
        for (const std::string& id : document.nodeIds()) {
            f2::Node node = document.node(id);

            const std::string text = improve(node.dialogue);
            if (text != node.dialogue) {
                document.setDialogue(id, text);
                ++changed;
            }

            for (std::size_t i = 0; i < node.options.size(); ++i) {
                const std::string optionText = improve(node.options.at(i).text);
                if (optionText != node.options.at(i).text) {
                    node.options.at(i).text = optionText;
                    document.setOption(id, i, node.options.at(i));
                    ++changed;
                }
            }
        }

        sink.info("Changed " + std::to_string(changed) + " text(s).");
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
