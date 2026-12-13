#pragma once
//
// Public plugin API for VaultScript, version 2.
//
// This header is the stable contract between the editor and a plugin.
// A plugin is a Windows DLL that exports three C functions:
//
//   extern "C" __declspec(dllexport) int  f2_plugin_api_version();
//   extern "C" __declspec(dllexport) void* f2_plugin_create();
//   extern "C" __declspec(dllexport) void f2_plugin_destroy(void*);
//
// Define F2_PLUGIN_EXPORTS before the include to get the export macro.
// The header uses the C++ standard library only, so a plugin does not need Qt.
//
// A plugin class inherits IPlugin and one or more of these interfaces:
//   IDialogueTransformer, IDialogueImporter, IDialogueExporter,
//   IDialogueValidator, IWorkflowPlugin, IGeneratorPlugin,
//   IEditorCommandPlugin.
//
// The editor finds the interfaces with dynamic_cast. Build the plugin with the
// same compiler family and C++ standard as the editor.
//
// Compatibility rules (docs/plugin-api.html, section 19):
//  - Build with the same compiler, the same C++ standard and the same C++
//    runtime as the editor. Do not mix a static and a dynamic runtime: a string
//    made by one runtime must not be freed by the other.
//  - Debug and Release Qt libraries do not mix. Use the same Qt kit and the
//    same build type as the editor.
//  - An object that the editor passes (DialogueDocument, ResultSink) belongs to
//    the editor. Do not delete it and do not keep a pointer to it after the
//    call returns.
//  - An object that the plugin returns by value belongs to the caller. The
//    caller frees it with the same runtime.
//  - Do not throw an exception across the border. The editor catches it and
//    reports an error, but that run is not valid and is rolled back.

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#  if defined(F2_PLUGIN_EXPORTS)
#    define F2_PLUGIN_API extern "C" __declspec(dllexport)
#  else
#    define F2_PLUGIN_API extern "C"
#  endif
#else
#  if defined(F2_PLUGIN_EXPORTS)
#    define F2_PLUGIN_API extern "C" __attribute__((visibility("default")))
#  else
#    define F2_PLUGIN_API extern "C"
#  endif
#endif

namespace f2 {

//! Version of this API. The editor and the plugin must agree.
constexpr int kApiVersion = 2;

//! What a plugin does. One plugin reports one primary category.
enum class Category {
    Transformer = 0, //!< Changes the document, for example text or layout
    Importer = 1,    //!< Reads a file into the document
    Exporter = 2,    //!< Writes the document to a file
    Validator = 3,   //!< Reads the document and reports problems
    Workflow = 4,    //!< Runs a sequence of steps on the document
    Generator = 5,   //!< Writes a new dialogue from a short brief
    EditorCommand = 6 //!< Adds commands to the editor
};

//! Number of categories. Useful for loops and arrays.
constexpr int kCategoryCount = 7;

//! Stable name of a category, for settings and reports
inline const char* categoryName(Category category)
{
    switch (category) {
    case Category::Transformer: return "transformer";
    case Category::Importer: return "importer";
    case Category::Exporter: return "exporter";
    case Category::Validator: return "validator";
    case Category::Workflow: return "workflow";
    case Category::Generator: return "generator";
    case Category::EditorCommand: return "editor_command";
    }
    return "unknown";
}

//! Readable name of a category, for the plugin dialog
inline const char* categoryLabel(Category category)
{
    switch (category) {
    case Category::Transformer: return "Dialogue transformer";
    case Category::Importer: return "Importer";
    case Category::Exporter: return "Exporter";
    case Category::Validator: return "Validator";
    case Category::Workflow: return "Workflow";
    case Category::Generator: return "Generator";
    case Category::EditorCommand: return "Editor command";
    }
    return "Unknown";
}

//! Bit for one category, for a set of supported categories
inline unsigned categoryBit(Category category)
{
    return 1u << static_cast<unsigned>(category);
}

//! What a plugin is allowed to do. A plugin reports this; the editor does not enforce it.
enum Capability : unsigned {
    CapNone = 0u,
    CapReadDocument = 1u << 0,   //!< Reads nodes, options and links
    CapModifyDocument = 1u << 1, //!< Changes text, comments or options
    CapCreateNodes = 1u << 2,    //!< Adds nodes
    CapDeleteNodes = 1u << 3,    //!< Removes nodes
    CapReadFiles = 1u << 4,      //!< Reads files that the user chose
    CapWriteFiles = 1u << 5      //!< Writes files that the user chose
};

//! What the editor shows for one plugin
struct Metadata
{
    std::string id;          //!< Stable ID, for example "com.example.tidy_text"
    std::string name;        //!< Short name
    std::string author;
    std::string version;     //!< Plugin version, for example "2.0.0"
    std::string description; //!< One or two sentences
    Category category{Category::Transformer};
    unsigned capabilities{CapNone};
};

//! Where a player option goes
enum class TargetKind { Node = 0, Combat = 1, EndDialogue = 2 };

//! How the NPC reacts to a player option
enum class Reaction { Good = 0, Neutral = 1, Bad = 2 };

//! One player option
struct Option
{
    std::string text;
    TargetKind target{TargetKind::EndDialogue};
    std::string targetNodeId; //!< Node ID, or a skill check name, for TargetKind::Node
    Reaction reaction{Reaction::Neutral};
};

//! One dialogue node, as a value copy
struct Node
{
    std::string id;
    std::string speaker;
    std::string dialogue;
    std::string comments;
    std::vector<Option> options;
    double x{0};
    double y{0};
    bool hasPosition{false};
};

//! Project-wide data
struct ProjectInfo
{
    std::string title;
    std::string entryNode;                  //!< First node that no option points at
    std::vector<std::string> skillChecks;   //!< Names that are valid option targets
    std::size_t nodeCount{0};
    std::size_t optionCount{0};
};

//! \brief The document that a plugin reads and changes
/*!
 * The editor implements this interface. Every write operation checks its
 * input first, so a plugin cannot make a reference that points at nothing:
 *
 *  - createNode() makes a unique ID.
 *  - deleteNode() removes the options that pointed at the node.
 *  - setOption() and addOption() reject a node target that does not exist.
 *  - connectNodes() needs two nodes that exist.
 *
 * A failed write returns false and changes nothing.
 */
class DialogueDocument
{
public:
    virtual ~DialogueDocument() = default;

    // ---- read ----

    //! Project data, entry node and the names that options may target
    virtual ProjectInfo projectInfo() const = 0;

    //! IDs of all nodes
    virtual std::vector<std::string> nodeIds() const = 0;

    //! True when the node exists
    virtual bool hasNode(std::string_view id) const = 0;

    //! Copy of one node; check hasNode() first
    virtual Node node(std::string_view id) const = 0;

    //! Targets of the outgoing links of a node
    virtual std::vector<std::string> connections(std::string_view from) const = 0;

    //! First node that no option points at, or the first node
    virtual std::string entryNode() const = 0;

    // ---- write ----

    //! Add a node. An empty or used ID is replaced by a unique one. Returns the new ID.
    virtual std::string createNode(std::string_view suggestedId = std::string_view()) = 0;

    //! Remove a node. Options that pointed at it now end the dialogue.
    virtual bool deleteNode(std::string_view id) = 0;

    //! Copy a node with its options, moved by 20 pixels. Returns the new ID, or empty on error.
    virtual std::string duplicateNode(std::string_view id) = 0;

    virtual bool setSpeaker(std::string_view id, std::string_view speaker) = 0;
    virtual bool setDialogue(std::string_view id, std::string_view text) = 0;
    virtual bool setComments(std::string_view id, std::string_view comments) = 0;
    virtual bool setPosition(std::string_view id, double x, double y) = 0;

    //! Set the project title
    virtual bool setTitle(std::string_view title) = 0;

    //! Append an option. A node target must exist or be a skill check name.
    virtual bool addOption(std::string_view nodeId, const Option& option) = 0;

    //! Replace an option. The same target rule applies.
    virtual bool setOption(std::string_view nodeId, std::size_t index, const Option& option) = 0;

    //! Remove an option by index
    virtual bool removeOption(std::string_view nodeId, std::size_t index) = 0;

    //! Move an option to another position in the same node
    virtual bool moveOption(std::string_view nodeId, std::size_t from, std::size_t to) = 0;

    //! Add a graph link between two existing nodes
    virtual bool connectNodes(std::string_view from, std::string_view to) = 0;

    //! Remove a graph link
    virtual bool disconnectNodes(std::string_view from, std::string_view to) = 0;
};

//! \brief Collects messages from a plugin
/*!
 * The editor passes a sink to every plugin call. Errors are shown to the user.
 * A validator usually writes warnings and info lines; a workflow may write
 * a report.
 */
class ResultSink
{
public:
    virtual ~ResultSink() = default;

    virtual void error(std::string_view message) { (void)message; }
    virtual void warning(std::string_view message) { (void)message; }
    virtual void info(std::string_view message) { (void)message; }
};

//! Base of every plugin. The editor calls initialize() once after the DLL loads.
class IPlugin
{
public:
    virtual ~IPlugin() = default;

    //! Name, author, version, category and capabilities
    virtual Metadata metadata() const = 0;

    //! Called once after the DLL loads. Return false to refuse to start.
    virtual bool initialize(ResultSink& sink)
    {
        (void)sink;
        return true;
    }

    //! Called before the DLL unloads
    virtual void shutdown() {}
};

//! Changes the open document
class IDialogueTransformer : public IPlugin
{
public:
    //! Return false to roll back every change
    virtual bool transform(DialogueDocument& document, ResultSink& sink) = 0;
};

//! Reads a file into the open document. The editor rolls back on false.
class IDialogueImporter : public IPlugin
{
public:
    virtual bool importFile(const std::string& path, DialogueDocument& document,
                            ResultSink& sink) = 0;
};

//! Writes the open document to a file
class IDialogueExporter : public IPlugin
{
public:
    virtual bool exportFile(const std::string& path, const DialogueDocument& document,
                            ResultSink& sink) = 0;
};

//! Reads the document and reports problems. It must not change the document.
class IDialogueValidator : public IPlugin
{
public:
    virtual bool validate(const DialogueDocument& document, ResultSink& sink) = 0;
};

//! Runs a sequence of steps on the document. The editor rolls back on false.
class IWorkflowPlugin : public IPlugin
{
public:
    virtual bool run(DialogueDocument& document, ResultSink& sink) = 0;
};

//! Writes a new dialogue from a short brief. The editor rolls back on false.
class IGeneratorPlugin : public IPlugin
{
public:
    virtual bool generate(const std::string& brief, DialogueDocument& document,
                          ResultSink& sink) = 0;
};

//! Adds commands to the editor. The editor runs one command at a time.
class IEditorCommandPlugin : public IPlugin
{
public:
    //! Command names, for example { "sort_nodes", "check_links" }
    virtual std::vector<std::string> commands() const = 0;

    //! Run one command from commands(). Return false to roll back.
    virtual bool runCommand(std::string_view command, DialogueDocument& document,
                            ResultSink& sink) = 0;
};

// ---- required exports ----

//! Returns kApiVersion. The editor rejects another value.
F2_PLUGIN_API int f2_plugin_api_version();

//! Creates the plugin. The editor owns the object and destroys it with f2_plugin_destroy().
F2_PLUGIN_API void* f2_plugin_create();

//! Destroys a pointer from f2_plugin_create()
F2_PLUGIN_API void f2_plugin_destroy(void* plugin);

} // namespace f2
