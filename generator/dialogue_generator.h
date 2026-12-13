#pragma once

#include <QString>

#include "generator/dialogue_spec.h"

namespace Fallout2 {

//! The short brief that the wizard turns into a dialogue
struct DialogueBrief
{
    QString npcName;                  //!< The character who talks
    QString playerName;               //!< Who the player is
    QString topic;                    //!< What the dialogue is about
    QString tone;                     //!< Neutral, friendly, threatening...
    QString setting;                  //!< Where the talk takes place
    QString language{QStringLiteral("English")};
    int nodeCount{6};                 //!< How many nodes to write
    int optionsPerNode{2};            //!< Player options per node
    bool includeCombat{false};        //!< Add one option that starts a fight
};

//! \brief Writes a dialogue from a brief, with an AI model or with templates
class DialogueGenerator
{
public:
    //! Instructions for the model: answer with one JSON object only
    static QString systemPrompt();

    //! The user prompt for \p brief, including the JSON shape and the rules
    static QString buildPrompt(const DialogueBrief& brief);

    //! A small dialogue that uses no AI service and no network
    static DialogueSpec fromTemplate(const DialogueBrief& brief);
};

} // namespace Fallout2
