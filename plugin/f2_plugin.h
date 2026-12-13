#pragma once
//
// Plugin API for VaultScript, the Fallout 2 dialogue editor.
//
// A plugin is a Windows DLL that changes dialogue text. The editor calls
// f2_plugin_transform() for each piece of text in the project, then writes
// the result back into the model.
//
// Write a plugin:
//   1. Define F2_PLUGIN_EXPORTS before you include this header.
//   2. Implement the five exported functions below.
//   3. Build a shared library (MODULE in CMake) and copy the .dll into the
//      editor's "dialogue-plugins" folder.
//
// The easiest start is the plugin wizard: Tools > Create Plugin...

#include <cstddef>

//! The API version this header describes. The editor rejects other versions.
#define F2_PLUGIN_API_VERSION 1

//! Bit flags for F2PluginInfo::scope
#define F2_PLUGIN_SCOPE_DIALOGUE 0x1u //!< Node dialogue text
#define F2_PLUGIN_SCOPE_COMMENTS 0x2u //!< Node comments
#define F2_PLUGIN_SCOPE_OPTIONS 0x4u  //!< Player option text

#if defined(F2_PLUGIN_EXPORTS)
#  if defined(_WIN32)
#    define F2_PLUGIN_EXPORT extern "C" __declspec(dllexport)
#  else
#    define F2_PLUGIN_EXPORT extern "C" __attribute__((visibility("default")))
#  endif
#else
#  define F2_PLUGIN_EXPORT
#endif

//! What the editor shows for one plugin.
/*!
 * All members are read once, after the DLL loads. The editor copies the
 * strings, so they may live in the DLL for its whole lifetime.
 */
struct F2PluginInfo
{
    int api_version;         //!< Must be F2_PLUGIN_API_VERSION
    const char* id;          //!< Stable ID, for example "com.example.tidy_text"
    const char* name;        //!< Short name, for example "Tidy Text"
    const char* version;     //!< Plugin version, for example "1.0.0"
    const char* author;      //!< Author name
    const char* description; //!< One or two sentences for the plugin list
    const char* action_label; //!< Menu entry, for example "Tidy Text (remove double spaces)"
    unsigned int scope;      //!< F2_PLUGIN_SCOPE_* flags: which text the plugin wants
};

//! Plugin metadata. Must return a pointer that stays valid until unload.
F2_PLUGIN_EXPORT const F2PluginInfo* f2_plugin_info(void);

//! Called once after the DLL loads. Return 0 to accept, other values to reject.
F2_PLUGIN_EXPORT int f2_plugin_init(void);

//! Allocate memory that the editor later frees with f2_plugin_free().
F2_PLUGIN_EXPORT void* f2_plugin_alloc(std::size_t size);

//! Free memory from f2_plugin_transform(); pass the pointer the editor got.
F2_PLUGIN_EXPORT void f2_plugin_free(void* pointer);

//! Change one piece of UTF-8 text.
/*!
 * \param text the current text, never null
 * \return new UTF-8 text from f2_plugin_alloc(), or null when nothing changes.
 *         The editor frees the buffer with f2_plugin_free().
 */
F2_PLUGIN_EXPORT const char* f2_plugin_transform(const char* text);
