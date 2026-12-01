#pragma once
#include <cstdint>

namespace buddy::kokoro {
// The bundled Kokoro model produces mono PCM16 at 24 kHz. Each request is a
// uint32 byte count and UTF-8 text. Responses are uint32-sized PCM blocks,
// followed by a zero count. Both endpoints run on little-endian Windows.
inline constexpr int sample_rate = 24'000;
inline constexpr std::uint32_t max_audio_bytes = 32 * 1024 * 1024;
}  // namespace buddy::kokoro
