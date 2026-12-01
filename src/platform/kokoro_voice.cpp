#include "platform/kokoro_voice.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <windows.h>
#include <wil/resource.h>
#include "core/text.h"
#include "core/caption.h"
#include "core/kokoro_stream.h"
#include "core/wav.h"
#include "platform/kokoro_download.h"
#include "platform/pcm_output.h"

namespace buddy::kokoro {
namespace fs = std::filesystem;

namespace {
bool read_exact(HANDLE pipe, void* data, DWORD size) {
    auto* next = static_cast<char*>(data);
    while (size) {
        DWORD count = 0;
        if (!ReadFile(pipe, next, size, &count, nullptr) || !count) return false;
        next += count;
        size -= count;
    }
    return true;
}
}

class Session {
public:
    static std::unique_ptr<Session> start(const fs::path& bundle, const fs::path& pack,
                                          const Voice& voice, int rate);
    ~Session() {
        writer_.reset();  // An idle helper exits when stdin closes.
        if (WaitForSingleObject(process_.get(), 20) == WAIT_TIMEOUT) TerminateProcess(process_.get(), 1);
        WaitForSingleObject(process_.get(), INFINITE);
    }
    bool alive() const { return WaitForSingleObject(process_.get(), 0) == WAIT_TIMEOUT; }
    bool generate(const std::string& text, std::stop_token stop,
                  const std::function<bool(std::string_view)>& consume);
private:
    wil::unique_handle process_, writer_, reader_;
};

std::unique_ptr<Session> Session::start(const fs::path& bundle, const fs::path& pack,
                                        const Voice& voice, int rate) {
    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    wil::unique_handle input, writer, output, reader;
    wil::unique_hfile errors;
    if (!CreatePipe(input.put(), writer.put(), &inherit, 4096) ||
        !CreatePipe(reader.put(), output.put(), &inherit, 65536) ||
        !SetHandleInformation(writer.get(), HANDLE_FLAG_INHERIT, 0) ||
        !SetHandleInformation(reader.get(), HANDLE_FLAG_INHERIT, 0)) return {};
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
                           (voice.id.front() == 'b' ? L"gb " : L"us ") + std::to_wstring(rate) + L" --stream";
    PROCESS_INFORMATION child{};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
                        nullptr, bundle.c_str(), &startup.StartupInfo, &child)) return {};
    wil::unique_handle thread(child.hThread);
    auto session = std::make_unique<Session>();
    session->process_.reset(child.hProcess);
    session->writer_ = std::move(writer);
    session->reader_ = std::move(reader);
    return session;
}

bool Session::generate(const std::string& text, std::stop_token stop,
                       const std::function<bool(std::string_view)>& consume) {
    if (text.empty() || text.size() > caption::kMaxSpeechBytes || stop.stop_requested()) return false;
    // Interrupt a blocked pipe read or slow inference. Never reuse an interrupted response.
    std::stop_callback cancel(stop, [this] { TerminateProcess(process_.get(), 1); });
    const auto length = static_cast<DWORD>(text.size());
    DWORD written = 0;
    if (!WriteFile(writer_.get(), &length, sizeof(length), &written, nullptr) || written != sizeof(length) ||
        !WriteFile(writer_.get(), text.data(), length, &written, nullptr) || written != length) return false;
    std::array<char, 32768> buffer{};
    DWORD total = 0, size = 0;
    while (!stop.stop_requested() && read_exact(reader_.get(), &size, sizeof(size))) {
        if (size == 0) return total != 0;
        if (size % 2 || size > max_audio_bytes - total) return false;
        total += size;
        while (size) {
            const DWORD chunk = (std::min)(size, static_cast<DWORD>(buffer.size()));
            if (!read_exact(reader_.get(), buffer.data(), chunk) || !consume({buffer.data(), chunk})) return false;
            size -= chunk;
        }
    }
    return false;
}

std::vector<std::uint8_t> synthesize(const fs::path& bundle, const fs::path& pack, const Voice& voice,
                                     int rate, const std::string& text, std::stop_token stop) {
    if (stop.stop_requested() || text.empty() || text.size() > caption::kMaxSpeechBytes) return {};
    auto session = Session::start(bundle, pack, voice, rate);
    std::vector<std::int16_t> samples;
    if (!session || !session->generate(text, stop, [&](std::string_view block) {
        const auto offset = samples.size();
        samples.resize(offset + block.size() / sizeof(std::int16_t));
        std::memcpy(samples.data() + offset, block.data(), block.size());
        return true;
    })) return {};
    return wav::encode_pcm16(samples, sample_rate, 1).bytes;
}

Narrator::Narrator(fs::path bundle, fs::path library, std::function<void(std::string)> report)
    : bundle_(std::move(bundle)), library_(std::move(library)), report_(std::move(report)) {}
Narrator::~Narrator() { stop(); }

void Narrator::configure(std::string voice, int rate) {
    if (voice == voice_ && rate == rate_) return;
    stop();
    session_.reset();
    prepared_text_.clear();
    prepared_pcm_.clear();
    voice_ = std::move(voice);
    rate_ = rate;
}

void Narrator::set_muted(bool muted) {
    muted_ = muted;
    if (muted) {
        stop();
        session_.reset();
        prepared_text_.clear();
        prepared_pcm_.clear();
    }
}

void Narrator::stop() {
    if (worker_.joinable()) { worker_.request_stop(); worker_.join(); }
}

bool Narrator::ensure_session() {
    if (session_ && session_->alive()) return true;
    const auto* voice = find(voice_);
    const auto pack = voice ? pack_path(*voice, bundle_, library_) : fs::path{};
    if (pack.empty()) return false;
    session_ = Session::start(bundle_, pack, *voice, rate_);
    return session_ != nullptr;
}

void Narrator::prepare() {
    // A joinable worker either owns the session or has already left it warm.
    if (!muted_ && !worker_.joinable() && !session_)
        worker_ = std::jthread([this] { ensure_session(); });
}

void Narrator::speak(std::string text, std::function<void(bool)> finished, std::string next) {
    const auto start = std::chrono::steady_clock::now();
    stop();
    if (muted_ || text::trim_ascii(text).empty()) return;
    worker_ = std::jthread([this, start, finished = std::move(finished), next = std::move(next),
                            text = text::truncate_utf8(text, caption::kMaxSpeechBytes)](std::stop_token stop) {
        const bool prepared = finished && prepared_text_ == text && !prepared_pcm_.empty();
        // Eight seconds of queue space allows inference to run ahead of playback.
        PcmOutput output(sample_rate, 400, stop, [&] {
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
            report_("Kokoro (" + voice_ + "). Playback started in " + std::to_string(ms.count()) +
                    (prepared ? " ms (prepared step)." : " ms."));
        });
        bool ok = false;
        if (prepared) ok = output.write(prepared_pcm_);
        else if (ensure_session()) {
            ok = session_->generate(text, stop, [&](std::string_view pcm) { return output.write(pcm); });
            if (!ok) session_.reset();
        }
        prepared_text_.clear();
        prepared_pcm_.clear();
        if (ok) ok = output.flush();
        if (ok && !next.empty() && !stop.stop_requested() && ensure_session()) {
            // At most one local clip. A failed lookahead never fails the current step.
            if (session_->generate(next, stop, [&](std::string_view pcm) {
                if (prepared_pcm_.size() + pcm.size() > 1024 * 1024) return false;
                prepared_pcm_.append(pcm);
                return true;
            })) prepared_text_ = next;
            else { prepared_pcm_.clear(); session_.reset(); }
        }
        if (ok) ok = output.finish();
        if (stop.stop_requested()) return;
        if (!ok) report_("Kokoro could not play " + voice_ + ". Check the installed voice and audio output.");
        if (finished) finished(ok);
    });
}
}  // namespace buddy::kokoro
