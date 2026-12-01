#include "providers/elevenlabs.h"

#include <set>
#include <nlohmann/json.hpp>
#include "core/caption.h"
#include "core/settings.h"
#include "core/text.h"

namespace buddy::elevenlabs {
namespace {
std::string error_for(const HttpResponse& response) {
    if (response.outcome == HttpOutcome::Cancelled) return "ElevenLabs request cancelled.";
    if (response.outcome != HttpOutcome::Completed) return "Could not reach ElevenLabs. Check your connection.";
    switch (response.status) {
        case 200: return {};
        case 401: return "ElevenLabs rejected the API key. Check the key and account credits.";
        case 403: return "ElevenLabs denied access. Check the permissions on your key and voice.";
        case 404: return "ElevenLabs could not find this voice. Check the voice ID.";
        case 429: return "ElevenLabs is limiting requests. Check your account usage and try again.";
        default: return "ElevenLabs returned HTTP " + std::to_string(response.status) + ".";
    }
}
std::string encode_query(std::string_view value) {
    constexpr char hex[] = "0123456789ABCDEF";
    std::string result;
    for (unsigned char c : value) {
        if (text::is_ascii_alnum(c) || c == '-' || c == '_' || c == '.' || c == '~') result += char(c);
        else { result += '%'; result += hex[c >> 4]; result += hex[c & 15]; }
    }
    return result;
}
}

Catalog list_voices(IHttpTransport& http, const std::string& key, std::stop_token stop) {
    Catalog catalog;
    std::set<std::string> tokens;
    std::string token;
    do {
        HttpRequest request;
        request.method = "GET";
        request.url = std::string(origin) + "/v2/voices?page_size=100";
        if (!token.empty()) request.url += "&next_page_token=" + encode_query(token);
        request.headers = {{"xi-api-key", key}};
        request.idle_timeout_ms = 15000;
        std::string body;
        constexpr std::size_t limit = 4 * 1024 * 1024;
        bool oversized = false;
        HttpHandlers handlers;
        handlers.on_chunk = [&](std::string_view chunk) {
            if (chunk.size() > limit - body.size()) oversized = true;
            if (!oversized) body.append(chunk);
        };
        auto error = error_for(http.send(request, handlers, stop));
        if (!error.empty()) return {{}, std::move(error)};
        auto page = nlohmann::json::parse(body, nullptr, false);
        if (oversized || !page.is_object() || !page.contains("voices") || !page["voices"].is_array())
            return {{}, "ElevenLabs returned an unreadable voice list. You can enter a voice ID."};
        for (const auto& item : page["voices"]) {
            if (!item.is_object() || !item.contains("voice_id") || !item["voice_id"].is_string() ||
                !item.contains("name") || !item["name"].is_string()) continue;
            auto id = item["voice_id"].get<std::string>();
            if (settings::valid_eleven_voice(id))
                catalog.voices.push_back({std::move(id), text::truncate_utf8(item["name"].get<std::string>(), 128)});
        }
        if (page.contains("has_more") && page["has_more"] == true) {
            if (!page.contains("next_page_token") || !page["next_page_token"].is_string())
                return {{}, "ElevenLabs omitted the next page of voices. You can enter a voice ID."};
            token = page["next_page_token"].get<std::string>();
            if (token.empty() || token.size() > 2048 || !tokens.insert(token).second || tokens.size() >= 32)
                return {std::move(catalog.voices), "Only part of the voice list could be loaded. You can enter a voice ID."};
        } else token.clear();
    } while (!token.empty() && !stop.stop_requested());
    return catalog;
}

std::string stream(IHttpTransport& http, const std::string& key, const std::string& voice,
                   const std::string& words, const std::function<bool(std::string_view)>& consume,
                   std::stop_token stop) {
    if (key.empty() || !settings::valid_eleven_voice(voice)) return "Save an ElevenLabs key and voice in Settings.";
    if (words.empty() || words.size() > caption::kMaxSpeechBytes) return "Invalid narration text.";
    HttpRequest request;
    request.url = std::string(origin) + "/v1/text-to-speech/" + voice + "/stream?output_format=pcm_24000";
    request.headers = {{"xi-api-key", key}, {"Content-Type", "application/json"}};
    request.body = nlohmann::json{{"model_id", "eleven_flash_v2_5"}, {"text", words}}.dump();
    request.idle_timeout_ms = 30000;
    std::stop_source transfer;
    std::stop_callback cancel(stop, [&] { transfer.request_stop(); });
    bool audio = false, failed = false;
    std::size_t bytes = 0;
    HttpHandlers handlers;
    handlers.on_head = [&](int status, std::string_view type) {
        auto mime = text::to_lower_ascii(type.substr(0, type.find(';')));
        audio = status == 200 && (mime.starts_with("audio/") || mime == "application/octet-stream");
    };
    handlers.on_chunk = [&](std::string_view chunk) {
        if (!audio || chunk.empty() || transfer.stop_requested()) return;
        bytes += chunk.size();
        if (bytes > 32 * 1024 * 1024 || !consume(chunk)) { failed = true; transfer.request_stop(); }
    };
    const auto response = http.send(request, handlers, transfer.get_token());
    if (failed && !stop.stop_requested()) return "ElevenLabs audio could not be played.";
    auto error = error_for(response);
    if (!error.empty()) return error;
    if (!audio || !bytes || bytes % 2) return "ElevenLabs returned incomplete or invalid audio.";
    return {};
}
}
