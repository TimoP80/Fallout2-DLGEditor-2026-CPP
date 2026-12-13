#pragma once

#include <QString>
#include <QStringList>

#include "plugin/f2_plugin_api.h"

namespace Fallout2 {

//! \brief ResultSink that keeps the messages for the user interface
class CollectingSink : public f2::ResultSink
{
public:
    void error(std::string_view message) override
    {
        errors << QString::fromUtf8(message.data(), int(message.size()));
    }

    void warning(std::string_view message) override
    {
        warnings << QString::fromUtf8(message.data(), int(message.size()));
    }

    void info(std::string_view message) override
    {
        infos << QString::fromUtf8(message.data(), int(message.size()));
    }

    bool hasErrors() const { return !errors.isEmpty(); }

    //! All messages, one per line, with a prefix per kind
    QStringList allMessages() const
    {
        QStringList lines;
        for (const QString& line : errors) {
            lines << QStringLiteral("Error: %1").arg(line);
        }
        for (const QString& line : warnings) {
            lines << QStringLiteral("Warning: %1").arg(line);
        }
        for (const QString& line : infos) {
            lines << line;
        }
        return lines;
    }

    QStringList errors;
    QStringList warnings;
    QStringList infos;
};

} // namespace Fallout2
