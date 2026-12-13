#include "plugin_project_writer.h"

#include <QDir>
#include <QFile>
#include <QStringList>

namespace {

const char* kCMakeTemplate = R"TEMPLATE(cmake_minimum_required(VERSION 3.21)
project({{SLUG}} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library({{SLUG}} MODULE plugin.cpp)
target_include_directories({{SLUG}} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

set_target_properties({{SLUG}} PROPERTIES
    PREFIX ""
    OUTPUT_NAME "{{SLUG}}"
)
)TEMPLATE";

const char* kBuildBatTemplate = R"TEMPLATE(@echo off
setlocal
cmake -S "%~dp0." -B "%~dp0build"
if errorlevel 1 goto :error
cmake --build "%~dp0build" --config Release
if errorlevel 1 goto :error
echo.
echo Build finished. The DLL is in the build folder.
echo Copy it into the "dialogue-plugins" folder next to the editor.
goto :end
:error
echo The build failed.
:end
pause
)TEMPLATE";

const char* kReadmeTemplate = R"TEMPLATE(# {{NAME}}

A {{CATEGORY}} plugin for VaultScript, the Fallout 2 dialogue editor.

- ID: {{ID}}
- Version: 1.0.0
- Author: {{AUTHOR}}
- Plugin API: 2

## What it does

{{DESCRIPTION}}

## Build

Run `build.bat`, or:

    cmake -S . -B build
    cmake --build build

You need CMake and a C++ compiler. Qt is not needed.

## Install

Copy `{{SLUG}}.dll` into the `dialogue-plugins` folder next to the editor,
then use Tools > Manage Plugins... > Reload in the editor.

## Change it

Open `plugin.cpp` and edit the class `Plugin`. The API is in `f2_plugin_api.h`.

- A transformer changes the open dialogue and returns false to roll back.
- An importer reads a file into the dialogue.
- An exporter writes the dialogue to a file.
- A validator only reports problems.
- A workflow runs a sequence of steps.
- A generator writes a new dialogue from a short brief.
- An editor command adds commands to the plugin dialog.

The editor runs every change inside a transaction. A false return, or a
document that fails validation, puts the dialogue back.
)TEMPLATE";

//! File and node helper code that every category may use
const char* kHelperSource = R"HELPER(
namespace {

f2::Metadata pluginMetadata()
{
    f2::Metadata metadata;
    metadata.id = "{{ID}}";
    metadata.name = "{{NAME}}";
    metadata.author = "{{AUTHOR}}";
    metadata.version = "1.0.0";
    metadata.description = "{{DESCRIPTION}}";
    metadata.category = f2::Category::{{CATEGORY_ENUM}};
    metadata.capabilities = {{CAPABILITIES}};
    return metadata;
}

} // namespace
)HELPER";

QString categoryEnum(f2::Category category)
{
    switch (category) {
    case f2::Category::Transformer: return QStringLiteral("Transformer");
    case f2::Category::Importer: return QStringLiteral("Importer");
    case f2::Category::Exporter: return QStringLiteral("Exporter");
    case f2::Category::Validator: return QStringLiteral("Validator");
    case f2::Category::Workflow: return QStringLiteral("Workflow");
    case f2::Category::Generator: return QStringLiteral("Generator");
    case f2::Category::EditorCommand: return QStringLiteral("EditorCommand");
    }
    return QStringLiteral("Transformer");
}

QString capabilities(f2::Category category)
{
    switch (category) {
    case f2::Category::Transformer:
        return QStringLiteral("f2::CapReadDocument | f2::CapModifyDocument");
    case f2::Category::Importer:
        return QStringLiteral("f2::CapReadDocument | f2::CapModifyDocument | "
                              "f2::CapCreateNodes | f2::CapReadFiles");
    case f2::Category::Exporter:
        return QStringLiteral("f2::CapReadDocument | f2::CapReadFiles | f2::CapWriteFiles");
    case f2::Category::Validator:
        return QStringLiteral("f2::CapReadDocument");
    case f2::Category::Workflow:
        return QStringLiteral("f2::CapReadDocument | f2::CapModifyDocument");
    case f2::Category::Generator:
        return QStringLiteral("f2::CapReadDocument | f2::CapModifyDocument | "
                              "f2::CapCreateNodes");
    case f2::Category::EditorCommand:
        return QStringLiteral("f2::CapReadDocument | f2::CapModifyDocument");
    }
    return QStringLiteral("f2::CapNone");
}

QString classSource(f2::Category category)
{
    switch (category) {
    case f2::Category::Transformer:
        return QStringLiteral(R"CLASS(
class Plugin : public f2::IDialogueTransformer
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    bool transform(f2::DialogueDocument& document, f2::ResultSink& sink) override
    {
        int changed = 0;
        for (const std::string& id : document.nodeIds()) {
            const f2::Node node = document.node(id);
            const std::string text = trim(node.dialogue);
            if (text != node.dialogue) {
                document.setDialogue(id, text);
                ++changed;
            }
        }
        sink.info("Trimmed " + std::to_string(changed) + " node text(s).");
        return true;
    }

private:
    static std::string trim(const std::string& text)
    {
        const std::size_t first = text.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) {
            return std::string();
        }
        const std::size_t last = text.find_last_not_of(" \t\r\n");
        return text.substr(first, last - first + 1);
    }
};
)CLASS");

    case f2::Category::Importer:
        return QStringLiteral(R"CLASS(
class Plugin : public f2::IDialogueImporter
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    bool importFile(const std::string& path, f2::DialogueDocument& document,
                    f2::ResultSink& sink) override
    {
        std::ifstream file(path);
        if (!file) {
            sink.error("Cannot open the file: " + path);
            return false;
        }

        // TODO: replace this sample with the real file format.
        // One line becomes one node.
        std::string line;
        int count = 0;
        while (std::getline(file, line)) {
            if (line.empty()) {
                continue;
            }
            const std::string id = document.createNode();
            document.setSpeaker(id, "Imported");
            document.setDialogue(id, line);
            ++count;
        }

        sink.info("Imported " + std::to_string(count) + " node(s).");
        return count > 0;
    }
};
)CLASS");

    case f2::Category::Exporter:
        return QStringLiteral(R"CLASS(
class Plugin : public f2::IDialogueExporter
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

        // TODO: replace this sample with the real file format.
        for (const std::string& id : document.nodeIds()) {
            const f2::Node node = document.node(id);
            file << id << '\t' << node.speaker << '\t' << node.dialogue << '\n';
        }
        sink.info("Wrote " + std::to_string(document.nodeIds().size()) + " node(s).");
        return true;
    }
};
)CLASS");

    case f2::Category::Validator:
        return QStringLiteral(R"CLASS(
class Plugin : public f2::IDialogueValidator
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    bool validate(const f2::DialogueDocument& document, f2::ResultSink& sink) override
    {
        int problems = 0;
        for (const std::string& id : document.nodeIds()) {
            const f2::Node node = document.node(id);
            if (node.dialogue.empty()) {
                sink.warning("Node " + id + " has no dialogue text.");
                ++problems;
            }
            for (std::size_t i = 0; i < node.options.size(); ++i) {
                if (node.options.at(i).text.empty()) {
                    sink.warning("Node " + id + " option " + std::to_string(i + 1)
                                 + " has no text.");
                    ++problems;
                }
            }
        }
        sink.info(std::to_string(problems) + " problem(s) found.");
        return true;
    }
};
)CLASS");

    case f2::Category::Workflow:
        return QStringLiteral(R"CLASS(
class Plugin : public f2::IWorkflowPlugin
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    bool run(f2::DialogueDocument& document, f2::ResultSink& sink) override
    {
        const f2::ProjectInfo info = document.projectInfo();
        sink.info("Title: " + info.title);
        sink.info("Entry node: " + info.entryNode);
        sink.info(std::to_string(info.nodeCount) + " node(s), "
                  + std::to_string(info.optionCount) + " option(s).");

        // A workflow may change the document. The editor rolls it back on false.
        sink.info("Workflow finished.");
        return true;
    }
};
)CLASS");

    case f2::Category::Generator:
        return QStringLiteral(R"CLASS(
class Plugin : public f2::IGeneratorPlugin
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    bool generate(const std::string& brief, f2::DialogueDocument& document,
                  f2::ResultSink& sink) override
    {
        if (brief.empty()) {
            sink.error("The brief is empty.");
            return false;
        }

        const std::string id = document.createNode("start");
        document.setSpeaker(id, "NPC");
        document.setDialogue(id, brief);

        f2::Option option;
        option.text = "Goodbye.";
        option.target = f2::TargetKind::EndDialogue;
        document.addOption(id, option);

        sink.info("Created the start node.");
        return true;
    }
};
)CLASS");

    case f2::Category::EditorCommand:
        return QStringLiteral(R"CLASS(
class Plugin : public f2::IEditorCommandPlugin
{
public:
    f2::Metadata metadata() const override { return pluginMetadata(); }

    std::vector<std::string> commands() const override
    {
        return { "count_nodes", "clear_comments" };
    }

    bool runCommand(std::string_view command, f2::DialogueDocument& document,
                    f2::ResultSink& sink) override
    {
        if (command == "count_nodes") {
            sink.info("The dialogue has " + std::to_string(document.nodeIds().size())
                      + " node(s).");
            return true;
        }

        if (command == "clear_comments") {
            for (const std::string& id : document.nodeIds()) {
                document.setComments(id, "");
            }
            sink.info("All comments are cleared.");
            return true;
        }

        sink.error("Unknown command: " + std::string(command));
        return false;
    }
};
)CLASS");
    }
    return QString();
}

//! Text that is safe inside a C++ string literal
QString cString(const QString& text)
{
    QString out = text;
    out.replace('\\', "\\\\");
    out.replace('"', "\\\"");
    out.replace("\r", "");
    out.replace('\n', "\\n");
    out.replace('\t', "\\t");
    return out;
}

bool writeFile(const QString& path, const QString& text, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        *error = QString("Cannot write %1").arg(QDir::toNativeSeparators(path));
        return false;
    }
    file.write(text.toUtf8());
    file.close();
    return true;
}

} // namespace

QString PluginProjectWriter::makeSlug(const QString& name)
{
    QString slug;
    for (const QChar c : name.toLower()) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            slug.append(c);
        } else if (!slug.isEmpty() && !slug.endsWith('_')) {
            slug.append('_');
        }
    }
    while (slug.endsWith('_')) {
        slug.chop(1);
    }
    return slug.isEmpty() ? QStringLiteral("my_plugin") : slug;
}

QString PluginProjectWriter::categoryLabel(f2::Category category)
{
    return QString::fromUtf8(f2::categoryLabel(category));
}

bool PluginProjectWriter::write(const PluginProjectRequest& request, QString* folder,
                                QString* error)
{
    const QString name = request.name.trimmed();
    const QString id = request.id.trimmed();
    const QString output = request.outputFolder.trimmed();

    if (name.isEmpty()) {
        *error = "Enter a plugin name.";
        return false;
    }
    if (id.isEmpty()) {
        *error = "Enter a plugin ID, for example com.example.my_plugin.";
        return false;
    }
    if (output.isEmpty()) {
        *error = "Choose an output folder.";
        return false;
    }

    const QString slug = makeSlug(name);
    const QString targetFolder = QDir(output).filePath(slug);
    if (!QDir().mkpath(targetFolder)) {
        *error = QString("Cannot create the folder %1")
                     .arg(QDir::toNativeSeparators(targetFolder));
        return false;
    }

    QFile apiHeader(":/wizard/f2_plugin_api.h");
    if (!apiHeader.open(QIODevice::ReadOnly | QIODevice::Text)) {
        *error = "The plugin API header is missing from this tool.";
        return false;
    }
    const QString apiText = QString::fromUtf8(apiHeader.readAll());
    apiHeader.close();

    const QString description = request.description.trimmed().isEmpty()
        ? QStringLiteral("Add a description.")
        : request.description.trimmed();
    const QString author = request.author.trimmed().isEmpty()
        ? QStringLiteral("Unknown")
        : request.author.trimmed();

    QString helper = QString::fromUtf8(kHelperSource);
    helper.replace("{{CAPABILITIES}}", capabilities(request.category));
    helper.replace("{{CATEGORY_ENUM}}", categoryEnum(request.category));
    helper.replace("{{DESCRIPTION}}", cString(description));
    helper.replace("{{AUTHOR}}", cString(author));
    helper.replace("{{ID}}", cString(id));
    helper.replace("{{NAME}}", cString(name));

    QString source;
    source += QStringLiteral("// %1 - a VaultScript plugin.\n").arg(name);
    source += QStringLiteral("// Category: %1\n").arg(categoryLabel(request.category));
    source += QStringLiteral("// Edit the class Plugin below. The rest can stay as it is.\n\n");
    source += QStringLiteral("#define F2_PLUGIN_EXPORTS\n");
    source += QStringLiteral("#include \"f2_plugin_api.h\"\n\n");
    source += QStringLiteral("#include <fstream>\n#include <string>\n#include <string_view>\n");
    source += QStringLiteral("#include <vector>\n\n");
    source += helper;
    source += classSource(request.category);
    source += QStringLiteral(R"TAIL(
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
)TAIL");

    QString cmakeText = QString::fromUtf8(kCMakeTemplate);
    cmakeText.replace("{{SLUG}}", slug);

    QString readme = QString::fromUtf8(kReadmeTemplate);
    readme.replace("{{CATEGORY}}", categoryLabel(request.category).toLower());
    readme.replace("{{DESCRIPTION}}", description);
    readme.replace("{{AUTHOR}}", author);
    readme.replace("{{ID}}", id);
    readme.replace("{{NAME}}", name);
    readme.replace("{{SLUG}}", slug);

    const QString buildBat = QString::fromUtf8(kBuildBatTemplate);

    if (!writeFile(QDir(targetFolder).filePath("f2_plugin_api.h"), apiText, error)
        || !writeFile(QDir(targetFolder).filePath("plugin.cpp"), source, error)
        || !writeFile(QDir(targetFolder).filePath("CMakeLists.txt"), cmakeText, error)
        || !writeFile(QDir(targetFolder).filePath("README.md"), readme, error)
        || !writeFile(QDir(targetFolder).filePath("build.bat"), buildBat, error)) {
        return false;
    }

    if (folder) {
        *folder = targetFolder;
    }
    return true;
}
