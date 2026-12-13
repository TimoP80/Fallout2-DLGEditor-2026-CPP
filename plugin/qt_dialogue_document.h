#pragma once

#include <QString>

#include "plugin/f2_plugin_api.h"

namespace Fallout2 {

class DialogueModel;

//! \brief Adapts the editor's DialogueModel to the public f2::DialogueDocument
/*!
 * The adapter checks every write:
 *  - node IDs are unique,
 *  - editor links need two existing nodes,
 *  - option node targets need an existing node or a skill check name.
 *
 * The model stays independent of GUI code, so a headless test can use this
 * class without a window.
 */
class QtDialogueDocument : public f2::DialogueDocument
{
public:
    explicit QtDialogueDocument(DialogueModel& model);

    f2::ProjectInfo projectInfo() const override;
    std::vector<std::string> nodeIds() const override;
    bool hasNode(std::string_view id) const override;
    f2::Node node(std::string_view id) const override;
    std::vector<std::string> connections(std::string_view from) const override;
    std::string entryNode() const override;

    std::string createNode(std::string_view suggestedId) override;
    bool deleteNode(std::string_view id) override;
    std::string duplicateNode(std::string_view id) override;
    bool setSpeaker(std::string_view id, std::string_view speaker) override;
    bool setDialogue(std::string_view id, std::string_view text) override;
    bool setComments(std::string_view id, std::string_view comments) override;
    bool setPosition(std::string_view id, double x, double y) override;
    bool setTitle(std::string_view title) override;

    bool addOption(std::string_view nodeId, const f2::Option& option) override;
    bool setOption(std::string_view nodeId, std::size_t index, const f2::Option& option) override;
    bool removeOption(std::string_view nodeId, std::size_t index) override;
    bool moveOption(std::string_view nodeId, std::size_t from, std::size_t to) override;

    bool connectNodes(std::string_view from, std::string_view to) override;
    bool disconnectNodes(std::string_view from, std::string_view to) override;

private:
    //! True when the target of an option points at a node or a skill check
    bool targetIsValid(const f2::Option& option) const;

    DialogueModel& m_model;
};

//! Convert a QString to a UTF-8 std::string
std::string toStdText(const QString& text);

//! Convert a UTF-8 std::string_view to a QString
QString fromStdText(std::string_view text);

//! Convert an option to the model type
struct PlayerOption;
struct SkillCheck;

} // namespace Fallout2
