#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace buddy::pointing {

struct UtteranceRoute {
    bool is_pointing = false;
    bool has_target = false;
    std::string text;
};

struct CandidateItem {
    int id = 0;
    std::string label;
    std::string type;
    std::string location;  // "active_window" or "taskbar"
};

struct PromptTexts {
    std::string system_prompt;
    std::string user_json;
};

enum class DecisionKind { Point, Clarify, None, Invalid };

struct PointingDecision {
    DecisionKind kind = DecisionKind::Invalid;
    int element_id = 0;
    std::string text;  // optional cue for Point, or message for Clarify/None
};

enum class IntentDecision { Pointing, Chat, Invalid };

// Classifies typed or spoken input as a pointing/screen-guidance request while preserving the
// complete trimmed utterance for model reasoning.
UtteranceRoute classify_utterance(std::string_view input);

// Polite or indirect requests may need a text-only model decision before any controls are read.
bool needs_intent_decision(std::string_view input);

// Cleans Explorer taskbar labels such as "Obsidian pinned" or "Vivaldi - 1 running window".
std::string taskbar_app_name(std::string_view label);

// Builds a text-only chat-versus-pointing intent request.
PromptTexts build_intent_prompt(std::string_view utterance);
IntentDecision parse_intent_decision(std::string_view raw);

// JSON schema for OpenAI-compatible local servers that enforce structured output.
nlohmann::json selection_schema();

// Builds the bounded system and user messages for selecting a visible control.
PromptTexts build_prompt(std::string_view utterance, std::span<const CandidateItem> candidates);

// Strictly parses and validates a model selection response against [1, max_id].
PointingDecision parse_decision(std::string_view raw, int max_id);

}  // namespace buddy::pointing
