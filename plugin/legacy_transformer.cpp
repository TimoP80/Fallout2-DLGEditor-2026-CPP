#include "plugin/legacy_transformer.h"

#include <cstring>

namespace Fallout2 {

namespace {

std::string textOf(const char* pointer)
{
    return pointer ? std::string(pointer) : std::string();
}

} // namespace

LegacyTransformerPlugin::LegacyTransformerPlugin(const F2PluginInfo& info, TransformFn transform,
                                                 FreeFn release)
    : m_info(info)
    , m_transform(transform)
    , m_release(release)
{
}

f2::Metadata LegacyTransformerPlugin::metadata() const
{
    f2::Metadata result;
    result.id = textOf(m_info.id);
    result.name = textOf(m_info.name);
    result.author = textOf(m_info.author);
    result.version = textOf(m_info.version);
    result.description = textOf(m_info.description);
    result.category = f2::Category::Transformer;
    result.capabilities = f2::CapReadDocument | f2::CapModifyDocument;
    return result;
}

bool LegacyTransformerPlugin::transformText(const std::string& text, std::string* out) const
{
    if (!m_transform || !m_release || !out) {
        return false;
    }
    const char* result = m_transform(text.c_str());
    if (!result) {
        return false;
    }
    *out = std::string(result);
    m_release(const_cast<char*>(result));
    return true;
}

bool LegacyTransformerPlugin::transform(f2::DialogueDocument& document, f2::ResultSink& sink)
{
    (void)sink;
    if (!m_transform || !m_release) {
        return false;
    }

    const unsigned int scope = m_info.scope;

    for (const std::string& id : document.nodeIds()) {
        f2::Node node = document.node(id);
        bool changed = false;

        if ((scope & F2_PLUGIN_SCOPE_DIALOGUE) != 0) {
            std::string out;
            if (transformText(node.dialogue, &out) && out != node.dialogue) {
                node.dialogue = out;
                document.setDialogue(id, node.dialogue);
                changed = true;
            }
        }

        if ((scope & F2_PLUGIN_SCOPE_COMMENTS) != 0) {
            std::string out;
            if (transformText(node.comments, &out) && out != node.comments) {
                node.comments = out;
                document.setComments(id, node.comments);
                changed = true;
            }
        }

        if ((scope & F2_PLUGIN_SCOPE_OPTIONS) != 0) {
            for (std::size_t i = 0; i < node.options.size(); ++i) {
                std::string out;
                if (transformText(node.options.at(i).text, &out) && out != node.options.at(i).text) {
                    node.options.at(i).text = out;
                    document.setOption(id, i, node.options.at(i));
                    changed = true;
                }
            }
        }

        (void)changed;
    }

    return true;
}

} // namespace Fallout2
