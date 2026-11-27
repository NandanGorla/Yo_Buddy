#include "platform/kokoro_download.h"
#include <array>
#include <fstream>
#include <windows.h>
#include <bcrypt.h>
#include <objbase.h>
#include <wil/resource.h>

namespace buddy::kokoro {
namespace fs = std::filesystem;
namespace {
bool verified(const std::string& bytes, const Voice& voice) {
    if (bytes.size() != pack_bytes) return false;
    std::array<unsigned char, 32> digest{};
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data())),
                   static_cast<ULONG>(bytes.size()), digest.data(), static_cast<ULONG>(digest.size())) < 0) return false;
    constexpr std::string_view hex = "0123456789abcdef";
    for (size_t i = 0; i < digest.size(); ++i) {
        if (voice.sha256[2*i] != hex[digest[i] >> 4] || voice.sha256[2*i+1] != hex[digest[i] & 15]) return false;
    }
    return true;
}

bool valid_file(const fs::path& path, const Voice& voice) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() != static_cast<std::streamoff>(pack_bytes)) return false;
    file.seekg(0);
    std::string bytes(pack_bytes, '\0');
    return file.read(bytes.data(), bytes.size()) && verified(bytes, voice);
}
}  // namespace

fs::path pack_path(const Voice& voice, const fs::path& bundle, const fs::path& library) {
    const auto filename = std::string(voice.id) + ".bin";
    if (voice.id == default_voice && valid_file(bundle / filename, voice)) return bundle / filename;
    if (valid_file(library / filename, voice)) return library / filename;
    return {};
}

bool installed(const Voice& voice, const fs::path& bundle, const fs::path& library) {
    return !pack_path(voice, bundle, library).empty();
}

std::string download(const Voice& voice, const fs::path& library, IHttpTransport& transport, std::stop_token stop) {
    HttpRequest request;
    request.method = "GET";
    request.url = "https://huggingface.co/onnx-community/Kokoro-82M-v1.0-ONNX/resolve/"
                  "468588286ebb2dd77c25b9771e5d165896538cce/voices/" + std::string(voice.id) + ".bin";
    request.public_asset = true;
    std::string bytes;
    bytes.reserve(pack_bytes);
    std::stop_source transfer;
    std::stop_callback cancel(stop, [&] { transfer.request_stop(); });
    const auto response = transport.send(request, {{}, [&](std::string_view part) {
        if (part.size() > pack_bytes - bytes.size()) transfer.request_stop();
        else bytes.append(part);
    }}, transfer.get_token());
    if (stop.stop_requested()) return "Download cancelled.";
    if (response.outcome != HttpOutcome::Completed || response.status != 200 || !verified(bytes, voice))
        return "Voice download failed verification or could not be reached. Check your connection and retry.";

    std::error_code ec;
    fs::create_directories(library, ec);
    if (ec) return "Could not create the voice library.";
    GUID id{};
    wchar_t suffix[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, suffix, 40)) return "Could not prepare the voice download.";
    const fs::path staged = library / (std::wstring(suffix) + L".part");
    auto cleanup = wil::scope_exit([&] { fs::remove(staged, ec); });
    std::ofstream file(staged, std::ios::binary);
    file.write(bytes.data(), bytes.size());
    file.close();
    const auto destination = library / (std::string(voice.id) + ".bin");
    if (!file || stop.stop_requested() || !MoveFileExW(staged.c_str(), destination.c_str(),
                                                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return "Could not save the downloaded voice. Retry in Settings.";
    return {};
}
}  // namespace buddy::kokoro
