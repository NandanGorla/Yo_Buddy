#include "platform/kokoro_voice.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <windows.h>
#include <mmsystem.h>
#include <wil/resource.h>
#include "core/text.h"
#include "core/caption.h"
#include "core/wav.h"
#include "platform/kokoro_download.h"

namespace buddy::kokoro {
namespace fs = std::filesystem;

std::vector<std::uint8_t> synthesize(const fs::path& bundle, const fs::path& pack, const Voice& voice,
                                     int rate, const std::string& text, std::stop_token stop) {
    if (stop.stop_requested() || text.empty() || text.size() > caption::kMaxSpeechBytes) return {};
    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    wil::unique_handle input, writer, output, reader;
    wil::unique_hfile errors;
    if (!CreatePipe(input.put(), writer.put(), &inherit, 4096) ||
        !CreatePipe(reader.put(), output.put(), &inherit, 65536)) return {};
    SetHandleInformation(writer.get(), HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(reader.get(), HANDLE_FLAG_INHERIT, 0);
    errors.reset(CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr));
    if (!errors) return {};

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = input.get();
    startup.StartupInfo.hStdOutput = output.get();
    startup.StartupInfo.hStdError = errors.get();
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<unsigned char> storage(size);
    startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &size)) return {};
    auto attributes = wil::scope_exit([&] { DeleteProcThreadAttributeList(startup.lpAttributeList); });
    HANDLE handles[] = {input.get(), output.get(), errors.get()};
    if (!UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                   handles, sizeof(handles), nullptr, nullptr)) return {};
    const auto exe = bundle / "buddy_narrator.exe";
    std::wstring command = L"buddy_narrator.exe \"" + pack.wstring() + L"\" " +
                           (voice.id.front() == 'b' ? L"gb " : L"us ") + std::to_wstring(rate);
    PROCESS_INFORMATION child{};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
                        nullptr, bundle.c_str(), &startup.StartupInfo, &child)) return {};
    wil::unique_handle process(child.hProcess), thread(child.hThread);
    auto reap = wil::scope_exit([&] {
        if (WaitForSingleObject(process.get(), 0) == WAIT_TIMEOUT) TerminateProcess(process.get(), 1);
        WaitForSingleObject(process.get(), INFINITE);
    });
    input.reset();
    output.reset();
    DWORD written = 0;
    if (!WriteFile(writer.get(), text.data(), static_cast<DWORD>(text.size()), &written, nullptr) ||
        written != text.size()) return {};
    writer.reset();

    std::vector<std::uint8_t> audio;
    std::array<std::uint8_t, 32768> chunk{};
    while (!stop.stop_requested()) {
        DWORD available = 0, count = 0;
        if (!PeekNamedPipe(reader.get(), nullptr, 0, nullptr, &available, nullptr)) break;
        if (!available) {
            if (WaitForSingleObject(process.get(), 10) == WAIT_OBJECT_0) {
                // Recheck the pipe after exit so the last write is always drained.
                if (!PeekNamedPipe(reader.get(), nullptr, 0, nullptr, &available, nullptr) || !available) break;
            } else continue;
        }
        if (!ReadFile(reader.get(), chunk.data(), (std::min)(available, static_cast<DWORD>(chunk.size())), &count, nullptr)) break;
        if (audio.size() + count > 32 * 1024 * 1024) return {};
        audio.insert(audio.end(), chunk.begin(), chunk.begin() + count);
    }
    while (!stop.stop_requested() && WaitForSingleObject(process.get(), 10) == WAIT_TIMEOUT) {}
    DWORD code = 1;
    if (stop.stop_requested() ||
        !GetExitCodeProcess(process.get(), &code) || code != 0) return {};
    return audio;
}

Narrator::Narrator(fs::path bundle, fs::path library, std::function<void(std::string)> report)
    : bundle_(std::move(bundle)), library_(std::move(library)), report_(std::move(report)) {}
void Narrator::configure(std::string voice, int rate) { voice_ = std::move(voice); rate_ = rate; }
void Narrator::set_muted(bool muted) { muted_ = muted; if (muted) stop(); }
void Narrator::stop() { if (worker_.joinable()) { worker_.request_stop(); worker_.join(); } }

void Narrator::speak(std::string text) {
    stop();
    if (muted_ || text::trim_ascii(text).empty()) return;
    worker_ = std::jthread([this, id = voice_, rate = rate_, text = text::truncate_utf8(text, caption::kMaxSpeechBytes)](std::stop_token stop) {
        const auto* voice = find(id);
        const auto pack = voice ? pack_path(*voice, bundle_, library_) : fs::path{};
        if (pack.empty()) {
            report_("Kokoro voice unavailable. Open Settings to install or repair " + id + ".");
            return;
        }
        auto audio = synthesize(bundle_, pack, *voice, rate, text, stop);
        if (stop.stop_requested()) return;
        auto duration = wav::duration_ms(audio);
        if (!duration || !*duration || !PlaySoundA(reinterpret_cast<const char*>(audio.data()), nullptr,
                                                   SND_MEMORY | SND_ASYNC | SND_NODEFAULT)) {
            report_("Kokoro could not play " + id + ". Check the bundled runtime and audio output.");
            return;
        }
        report_("Kokoro (" + id + ").");
        const auto end = GetTickCount64() + *duration + 150;
        while (!stop.stop_requested() && GetTickCount64() < end) Sleep(15);
        PlaySoundW(nullptr, nullptr, 0);
    });
}
}  // namespace buddy::kokoro
