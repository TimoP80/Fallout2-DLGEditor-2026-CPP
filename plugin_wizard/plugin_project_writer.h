#pragma once

#include <QString>

#include "plugin/f2_plugin_api.h"

//! What the user typed into the plugin creation tool.
struct PluginProjectRequest
{
    QString name;        //!< "My Text Plugin"
    QString id;          //!< "com.example.my_text_plugin"
    QString author;
    QString description;
    QString actionLabel; //!< Menu entry in the editor
    QString outputFolder;
    f2::Category category{f2::Category::Transformer};
};

//! \brief Writes a ready-to-build plugin project
/*!
 * The project holds the public plugin API header, a C++ source file for the
 * chosen category, a CMake project, a build.bat and a README. Qt is not
 * needed to build it.
 */
class PluginProjectWriter
{
public:
    //! Write the project into <outputFolder>/<slug>/. Returns false on error.
    static bool write(const PluginProjectRequest& request, QString* folder, QString* error);

    //! File and target name for a plugin name, for example "my_text_plugin"
    static QString makeSlug(const QString& name);

    //! Readable category name, for the wizard
    static QString categoryLabel(f2::Category category);
};
