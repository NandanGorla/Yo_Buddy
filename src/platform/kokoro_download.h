#pragma once
#include <filesystem>
#include "core/kokoro_catalog.h"
#include "providers/http.h"

namespace buddy::kokoro {
std::filesystem::path pack_path(const Voice& voice, const std::filesystem::path& bundle, const std::filesystem::path& library);
bool installed(const Voice& voice, const std::filesystem::path& bundle, const std::filesystem::path& library);
// Returns an empty string on success. Only verified voice tensors are published to the library.
std::string download(const Voice& voice, const std::filesystem::path& library, IHttpTransport& transport, std::stop_token stop);
}  // namespace buddy::kokoro
