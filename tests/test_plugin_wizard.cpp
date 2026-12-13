// Headless check for the plugin creation tool.
// It writes one project for each plugin category and checks the files, the
// API header and the example class of the category. Each category gets its own
// folder, so every generated project stays on disk and can be built.

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>

#include "plugin_wizard/plugin_project_writer.h"

namespace {

QString readText(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    const QString text = QString::fromUtf8(file.readAll());
    file.close();
    return text;
}

struct CategoryCase
{
    f2::Category category;
    const char* interfaceName;   //!< Interface that the template must implement
};

} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);

    int failures = 0;
    const auto check = [&failures](bool ok, const QString& what) {
        if (!ok) {
            qWarning().noquote() << "FAIL:" << what;
            ++failures;
        } else {
            qInfo().noquote() << "ok:" << what;
        }
    };

    const QString output = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QDir::currentPath();

    PluginProjectRequest request;
    request.name = "My Test Plugin";
    request.id = "com.example.my_test_plugin";
    request.author = "Test Author";
    request.description = "A \"quoted\" description.";
    request.actionLabel = "Run My Test Plugin";
    request.outputFolder = output;

    check(PluginProjectWriter::makeSlug("My Test Plugin") == "my_test_plugin", "slug from the name");
    check(PluginProjectWriter::makeSlug("  ") == "my_plugin", "empty name gets a default slug");

    const CategoryCase cases[] = {
        {f2::Category::Transformer, "f2::IDialogueTransformer"},
        {f2::Category::Importer, "f2::IDialogueImporter"},
        {f2::Category::Exporter, "f2::IDialogueExporter"},
        {f2::Category::Validator, "f2::IDialogueValidator"},
        {f2::Category::Workflow, "f2::IWorkflowPlugin"},
        {f2::Category::Generator, "f2::IGeneratorPlugin"},
        {f2::Category::EditorCommand, "f2::IEditorCommandPlugin"}
    };

    for (const CategoryCase& item : cases) {
        PluginProjectRequest caseRequest = request;
        caseRequest.category = item.category;
        // A separate slug per category, so the projects do not overwrite each other
        caseRequest.name = QStringLiteral("My Test Plugin %1")
                               .arg(PluginProjectWriter::categoryLabel(item.category));

        QString folder;
        QString error;
        const bool written = PluginProjectWriter::write(caseRequest, &folder, &error);
        check(written, QString("write the %1 project: %2")
                           .arg(PluginProjectWriter::categoryLabel(item.category), error));
        if (!written) {
            continue;
        }

        const QString slug = PluginProjectWriter::makeSlug(caseRequest.name);
        check(QFileInfo(folder).isDir(), QString("project folder exists: %1").arg(folder));
        check(QFileInfo(folder).fileName() == slug, "project folder is named from the slug");

        const QStringList files = {"f2_plugin_api.h", "plugin.cpp", "CMakeLists.txt",
                                   "README.md", "build.bat"};
        for (const QString& file : files) {
            check(QFileInfo(QDir(folder).filePath(file)).isFile(),
                  QString("%1 written for %2")
                      .arg(file, PluginProjectWriter::categoryLabel(item.category)));
        }

        const QString source = readText(QDir(folder).filePath("plugin.cpp"));
        check(!source.contains("{{"), "all tokens replaced in plugin.cpp");
        check(source.contains("\"com.example.my_test_plugin\""), "plugin ID in the source");
        check(source.contains(QString("\"%1\"").arg(caseRequest.name)), "plugin name in the source");
        check(source.contains("A \\\"quoted\\\" description."), "description is escaped");
        check(source.contains(item.interfaceName),
              QString("the template implements %1").arg(item.interfaceName));
        check(source.contains("F2_PLUGIN_API"), "the entry functions use the export macro");
        check(source.contains("f2_plugin_api_version"), "the source exports the API version");
        check(source.contains("f2_plugin_create"), "the source exports the create function");
        check(source.contains("f2_plugin_destroy"), "the source exports the destroy function");

        const QString cmake = readText(QDir(folder).filePath("CMakeLists.txt"));
        check(!cmake.contains("{{"), "all tokens replaced in CMakeLists.txt");
        check(cmake.contains(QString("add_library(%1 MODULE plugin.cpp)").arg(slug)),
              "CMake adds the module");
        check(cmake.contains("CMAKE_CXX_STANDARD 20"), "CMake uses C++20, like the editor");

        const QString readme = readText(QDir(folder).filePath("README.md"));
        check(readme.contains("Plugin API: 2"), "the README names API version 2");
        check(readme.contains(PluginProjectWriter::categoryLabel(item.category).toLower()),
              "the README names the category");

        const QString header = readText(QDir(folder).filePath("f2_plugin_api.h"));
        check(header.contains("kApiVersion = 2"), "API header is the version 2 header");
        check(header.contains("class IDialogueTransformer"), "API header has the interfaces");
    }

    // Missing input must fail with a message.
    PluginProjectRequest bad = request;
    bad.name.clear();
    QString badFolder;
    QString badError;
    check(!PluginProjectWriter::write(bad, &badFolder, &badError) && !badError.isEmpty(),
          "empty name is rejected");

    if (failures == 0) {
        qInfo("ALL WIZARD CHECKS PASSED");
        return 0;
    }
    qWarning("%d wizard check(s) failed", failures);
    return 1;
}
