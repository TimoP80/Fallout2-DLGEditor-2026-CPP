#pragma once

#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QObject>
#include <QPointF>
#include <QSharedPointer>
#include <QVector>

namespace Fallout2 {

// Forward declarations
class DialogueModel;

//! \brief One skill check of a dialogue node
/*!
 * The Fan Made Fallout Dialogue Tool declares skill checks inside a node.
 * A check is a small script procedure: the game rolls a skill and calls the
 * success or the failure target. Player options that use `linkflags
 * skill_check` link to the check name, not to a node.
 */
struct SkillCheck
{
    QString name;                 //!< Procedure name, e.g. "Wstr4_1_Intimidate"
    int skillNumber{0};           //!< FMF skill number (1..18), 0 when not set
    int difficultyModifier{0};    //!< Roll modifier, e.g. 5 or -5
    QString successTarget;        //!< Node ID when the roll passes
    QString failureTarget;        //!< Node ID when the roll fails

    //! Serialize the check to JSON
    QJsonObject toJson() const;

    //! Read the check from JSON
    static SkillCheck fromJson(const QJsonObject& json);

    //! Fallout 2 SKILL_* name of the skill number; empty when unknown
    static QString skillEnumName(int skillNumber);

    //! Readable skill name, e.g. "Speech"; empty when unknown
    static QString skillDisplayName(int skillNumber);
};

//! \brief One player response attached to a dialogue node
/*!
 * A player option is the line the player can pick. It either jumps to
 * another dialogue node, starts combat, or ends the conversation.
 */
struct PlayerOption
{
    //! Where the option leads when the player picks it
    enum class TargetType {
        Node,        //!< Jump to another dialogue node
        Combat,      //!< Start combat
        EndDialogue  //!< End the conversation
    };

    //! How the NPC reacts to this line
    enum class Reaction {
        Good,     //!< GOption: the reaction goes up
        Neutral,  //!< NOption: the reaction does not change
        Bad       //!< BOption: the reaction goes down
    };

    QString text;                                       //!< The player's line
    TargetType targetType{TargetType::EndDialogue};     //!< What happens on pick
    QString targetNodeId;                               //!< Target node (only for TargetType::Node)
    Reaction reaction{Reaction::Neutral};               //!< Good, neutral or bad reaction

    //! Serialize the option to JSON
    QJsonObject toJson() const;

    //! Read the option from JSON
    static PlayerOption fromJson(const QJsonObject& json);

    //! Stable string key used in JSON ("node", "combat", "end")
    static QString targetTypeKey(TargetType type);

    //! Parse a target type key; unknown keys become EndDialogue
    static TargetType targetTypeFromKey(const QString& key);

    //! Stable string key used in JSON ("good", "neutral", "bad")
    static QString reactionKey(Reaction reaction);

    //! Parse a reaction key; unknown keys become Neutral
    static Reaction reactionFromKey(const QString& key);
};

//! Abstract base class for all dialogue node types
/*!
 * Each node owns its unique ID, speaker name, dialogue text,
 * and connection metadata. Concrete subclasses add type-specific
 * fields (conditions, actions, skill checks, etc.).
 */
class Node : public QObject
{
    Q_OBJECT

public:
    explicit Node(const QString& id = QString(), QObject* parent = nullptr);
    virtual ~Node();

    //! Unique identifier for this node within its dialogue
    QString id() const;

    //! Set the node ID (used by the model when auto-generating IDs)
    void setId(const QString& id);

    //! Human-readable speaker/NPC name
    QString speaker() const;

    //! Set speaker name
    void setSpeaker(const QString& speaker);

    //! The dialogue text spoken by the speaker
    QString dialogueText() const;

    //! Set dialogue text
    void setDialogueText(const QString& text);

    //! Optional developer comments
    QString comments() const;

    //! Set developer comments
    void setComments(const QString& comments);

    //! Position of the node in the graph editor, or (-1, -1) when not set
    QPointF position() const;

    //! Set the position of the node in the graph editor
    void setPosition(const QPointF& position);

    //! Player responses attached to this node (may be empty)
    const QVector<PlayerOption>& playerOptions() const;

    //! Replace all player options
    void setPlayerOptions(const QVector<PlayerOption>& options);

    //! Append one player option
    void addPlayerOption(const PlayerOption& option);

    //! Skill checks declared for this node (may be empty)
    const QVector<SkillCheck>& skillChecks() const;

    //! Replace all skill checks
    void setSkillChecks(const QVector<SkillCheck>& checks);

    //! Append one skill check
    void addSkillCheck(const SkillCheck& check);

    //! True when a skill check with this name is on the node
    bool hasSkillCheck(const QString& name) const;

    //! Remove the option at \p index; false when the index is out of range
    bool removePlayerOption(int index);

    //! Replace the option at \p index; false when the index is out of range
    bool setPlayerOption(int index, const PlayerOption& option);

    //! Node type identifier (for serialization, UI display)
    virtual QString typeName() const;

    //! Convert node to JSON for serialization
    virtual QJsonObject toJson() const;

    //! Populate node from JSON (deserialization)
    virtual bool fromJson(const QJsonObject& json);

    //! Validate node data - returns list of validation messages
    virtual QStringList validate() const;

    //! Get the dialogue model this node belongs to
    DialogueModel* model() const;

    //! Set the dialogue model this node belongs to (used by the model)
    void setModel(DialogueModel* model);

    //! True when the node has edits that were not saved yet
    bool hasUnsavedChanges() const;

    //! Set the unsaved-changes flag
    void setHasUnsavedChanges(bool changed);

protected:
    QString m_id;
    QString m_speaker;
    QString m_dialogueText;
    QString m_comments;
    QVector<PlayerOption> m_playerOptions;
    QVector<SkillCheck> m_skillChecks;
    QPointF m_position{-1, -1};
    DialogueModel* m_model{nullptr};
    bool m_unsavedChanges{false};
};

} // namespace Fallout2
