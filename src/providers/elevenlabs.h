#pragma once

#include "providers/http.h"

namespace buddy::elevenlabs {
inline constexpr char origin[] = "https://api.elevenlabs.io";
inline constexpr char credential[] = "apikey/elevenlabs/https://api.elevenlabs.io";
inline constexpr int sample_rate = 24000;

struct Voice { std::string id, name; };
struct Catalog { std::vector<Voice> voices; std::string error; };
Catalog list_voices(IHttpTransport& http, const std::string& key, std::stop_token stop);

// Delivers raw, mono 16-bit little-endian PCM as it arrives. Empty result means success.
std::string stream(IHttpTransport& http, const std::string& key, const std::string& voice,
                   const std::string& text, const std::function<bool(std::string_view)>& consume,
                   std::stop_token stop);
}
