#include "core/pointing_select.h"

#include <catch2/catch_test_macros.hpp>

using namespace buddy::pointing;

TEST_CASE("pointing utterance classifier preserves full utterance and keeps chat separate", "[pointing]") {
    const auto explicit_voice = classify_utterance("  Hey buddy, point to Obsidian. ");
    CHECK(explicit_voice.is_pointing);
    CHECK(explicit_voice.has_target);
    CHECK(explicit_voice.text == "Hey buddy, point to Obsidian.");

    for (const auto* question : {"Where, where is Obsidian?", "Where is Paris?", "How do I find the mean?",
                                 "Hey Buddy, where is the settings menu?", "Where can I find my files?",
                                 "What's the capital?"}) {
        CHECK_FALSE(classify_utterance(question).is_pointing);
    }
    CHECK(needs_intent_decision("Where, where is Obsidian?"));
    CHECK(needs_intent_decision("Hey Buddy, where is the settings menu?"));
    CHECK_FALSE(needs_intent_decision("Where island ecosystems flourish"));

    const auto indirect = classify_utterance("I want to open Obsidian.");
    CHECK(indirect.is_pointing);
    CHECK(indirect.has_target);
    CHECK(indirect.text == "I want to open Obsidian.");

    CHECK(needs_intent_decision("I'd like to get back to my notes in Obsidian."));
    CHECK(needs_intent_decision("Could you return me to my notes in Obsidian?"));
    CHECK(needs_intent_decision("I'd like to learn about Obsidian's graph view."));
    CHECK_FALSE(needs_intent_decision("Tell me about Obsidian's graph view."));

    const auto missing_target = classify_utterance("Point to");
    CHECK(missing_target.is_pointing);
    CHECK_FALSE(missing_target.has_target);
    for (const auto* incomplete : {"Where is?", "Find me.", "Buddy, how do I find"}) {
        const auto route = classify_utterance(incomplete);
        CHECK(route.is_pointing);
        CHECK_FALSE(route.has_target);
    }

    CHECK_FALSE(classify_utterance("how do I start?").is_pointing);
    CHECK_FALSE(classify_utterance("Explain how a wheel turns.").is_pointing);
    CHECK_FALSE(classify_utterance("Show me how a wheel turns.").is_pointing);
    CHECK_FALSE(classify_utterance("what is a mutex").is_pointing);
    CHECK_FALSE(classify_utterance("where").is_pointing);
    CHECK_FALSE(classify_utterance("open").is_pointing);
}

TEST_CASE("text-only intent prompt keeps the complete request and parses a bounded decision", "[pointing]") {
    const std::string utterance = "Could you return me to my notes in Obsidian?";
    const auto prompt = build_intent_prompt(utterance);
    const auto user = nlohmann::json::parse(prompt.user_json);
    CHECK(user["utterance"] == utterance);
    CHECK_FALSE(user.contains("controls"));
    CHECK(prompt.system_prompt.find("indirect navigation request") != std::string::npos);

    CHECK(parse_intent_decision(R"({"intent":"pointing"})") == IntentDecision::Pointing);
    CHECK(parse_intent_decision("```json\n{\"intent\":\"chat\"}\n```") == IntentDecision::Chat);
    CHECK(parse_intent_decision(R"({"intent":"maybe"})") == IntentDecision::Invalid);
    CHECK(parse_intent_decision(R"({"intent":"pointing","controls":["private"]})") == IntentDecision::Invalid);
    CHECK(parse_intent_decision(std::string(513, 'x')) == IntentDecision::Invalid);
}

TEST_CASE("pointing decision parser handles direct, intermediate, clarify, fenced, and invalid outputs", "[pointing]") {
    const auto direct = parse_decision(R"({"action":"point","element_id":2,"cue":"Obsidian on taskbar"})", 4);
    CHECK(direct.kind == DecisionKind::Point);
    CHECK(direct.element_id == 2);
    CHECK(direct.text == "Obsidian on taskbar");

    const auto fenced = parse_decision("```json\n{\"action\":\"point\",\"element_id\":1,\"cue\":\"Open Start\\nnow\"}\n```", 4);
    CHECK(fenced.kind == DecisionKind::Point);
    CHECK(fenced.element_id == 1);
    CHECK(fenced.text == "Open Start now");

    const auto legacy = parse_decision(R"({"element_id":3})", 4);
    CHECK(legacy.kind == DecisionKind::Point);
    CHECK(legacy.element_id == 3);

    const auto clarify = parse_decision(R"({"action":"clarify","message":"Did you mean Display?"})", 4);
    CHECK(clarify.kind == DecisionKind::Clarify);
    CHECK(clarify.text == "Did you mean Display?");

    const auto absent = parse_decision(R"({"action":"none"})", 4);
    CHECK(absent.kind == DecisionKind::None);
    CHECK(absent.text == "I can't find it on screen.");

    CHECK(parse_decision(R"({"action":"point","element_id":0})", 4).kind == DecisionKind::Invalid);
    CHECK(parse_decision(R"({"action":"point","element_id":5})", 4).kind == DecisionKind::Invalid);
    CHECK(parse_decision(R"({"action":"point","element_id":"1"})", 4).kind == DecisionKind::Invalid);
    CHECK(parse_decision(R"({"action":"clarify","message":"   "})", 4).kind == DecisionKind::Invalid);
    CHECK(parse_decision("not json", 4).kind == DecisionKind::Invalid);
}

TEST_CASE("taskbar app name normalization cleans pinned and running window suffixes", "[pointing]") {
    CHECK(taskbar_app_name("Obsidian pinned") == "Obsidian");
    CHECK(taskbar_app_name("Vivaldi - 1 running window pinned") == "Vivaldi");
    CHECK(taskbar_app_name("Antigravity - 2 running windows") == "Antigravity");
    CHECK(taskbar_app_name("My - App") == "My - App");
}
