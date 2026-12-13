// Tidy Text: an example plugin for VaultScript.
// It removes repeated spaces and tabs, and trims both ends of each line.
//
// Build: cmake -S . -B build && cmake --build build
// Then copy tidy_text.dll into the editor's "dialogue-plugins" folder.

#define F2_PLUGIN_EXPORTS
#include "f2_plugin.h"

#include <cstdlib>
#include <cstring>
#include <string>

namespace {

const F2PluginInfo kInfo = {
    F2_PLUGIN_API_VERSION,
    "org.codebuff.modtools.tidy_text",
    "Tidy Text",
    "1.0.0",
    "Codebuff ModTools",
    "Removes repeated spaces and tabs, and trims both ends of the text.",
    "Tidy Text (clean up spaces)",
    F2_PLUGIN_SCOPE_DIALOGUE | F2_PLUGIN_SCOPE_COMMENTS | F2_PLUGIN_SCOPE_OPTIONS
};

std::string tidy(const std::string& input)
{
    std::string out;
    out.reserve(input.size());

    bool lastWasSpace = false;
    for (const char c : input) {
        const bool isSpace = (c == ' ' || c == '\t' || c == '\r');
        if (isSpace) {
            if (lastWasSpace) {
                continue;
            }
            out.push_back(' ');
            lastWasSpace = true;
            continue;
        }
        out.push_back(c);
        lastWasSpace = false;
    }

    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    const std::size_t start = out.find_first_not_of(' ');
    if (start == std::string::npos) {
        out.clear();
    } else if (start > 0) {
        out.erase(0, start);
    }

    return out;
}

} // namespace

extern "C" {

const F2PluginInfo* f2_plugin_info(void)
{
    return &kInfo;
}

int f2_plugin_init(void)
{
    return 0;
}

void* f2_plugin_alloc(std::size_t size)
{
    return std::malloc(size);
}

void f2_plugin_free(void* pointer)
{
    std::free(pointer);
}

const char* f2_plugin_transform(const char* text)
{
    if (text == nullptr) {
        return nullptr;
    }

    const std::string input(text);
    const std::string result = tidy(input);
    if (result == input) {
        return nullptr;
    }

    char* buffer = static_cast<char*>(std::malloc(result.size() + 1));
    if (buffer == nullptr) {
        return nullptr;
    }
    std::memcpy(buffer, result.c_str(), result.size() + 1);
    return buffer;
}

} // extern "C"
