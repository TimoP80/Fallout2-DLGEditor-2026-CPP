#pragma once

#include <cstddef>

#include "plugin/f2_plugin.h"
#include "plugin/f2_plugin_api.h"

namespace Fallout2 {

//! \brief Runs an API version 1 plugin (f2_plugin_*) as a v2 transformer
/*!
 * Version 1 plugins change one piece of text at a time. This adapter walks
 * the document and calls the old f2_plugin_transform() for each field that
 * the plugin asked for with its scope flags.
 *
 * Limits: a version 1 plugin can only change text, comments and option text.
 * It cannot add or remove nodes, change links or read project metadata.
 */
class LegacyTransformerPlugin : public f2::IDialogueTransformer
{
public:
    using TransformFn = const char* (*)(const char*);
    using FreeFn = void (*)(void*);

    LegacyTransformerPlugin(const F2PluginInfo& info, TransformFn transform, FreeFn release);

    f2::Metadata metadata() const override;
    bool transform(f2::DialogueDocument& document, f2::ResultSink& sink) override;

private:
    //! Run one text through the version 1 function; false when it gives no new text
    bool transformText(const std::string& text, std::string* out) const;

    F2PluginInfo m_info{};
    TransformFn m_transform{nullptr};
    FreeFn m_release{nullptr};
};

} // namespace Fallout2
