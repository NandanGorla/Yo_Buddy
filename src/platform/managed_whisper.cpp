#include <winsock2.h>
#include <iphlpapi.h>

#include "platform/managed_whisper.h"

#include <chrono>
#include <thread>
#include <vector>

#include "core/log.h"

namespace buddy {
namespace {

unsigned short loopback_port() {
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2,2), &data) != 0) return 0;
    const SOCKET socket_handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    unsigned short port = 0;
    if (socket_handle != INVALID_SOCKET) {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(socket_handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0) {
            int size = sizeof(address);
            if (getsockname(socket_handle, reinterpret_cast<sockaddr*>(&address), &size) == 0)
                port = ntohs(address.sin_port);
        }
        closesocket(socket_handle);
    }
    WSACleanup();
    return port;
}

bool owns_listener(DWORD pid, unsigned short port) {
    DWORD size = 0;
    if (GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0)
            != ERROR_INSUFFICIENT_BUFFER || size > 4u * 1024u * 1024u) return false;
    std::vector<unsigned char> buffer(size);
    if (GetExtendedTcpTable(buffer.data(), &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0)
            != NO_ERROR) return false;
    const auto* table = reinterpret_cast<const MIB_TCPTABLE_OWNER_PID*>(buffer.data());
    for (DWORD i = 0; i < table->dwNumEntries; ++i) {
        const auto& row = table->table[i];
        if (row.dwOwningPid == pid && row.dwLocalAddr == htonl(INADDR_LOOPBACK) &&
            ntohs(static_cast<unsigned short>(row.dwLocalPort)) == port) return true;
    }
    return false;
}

TranscriptionResult unavailable(std::string message) {
    return {false, {}, std::move(message)};
}

} // namespace

ManagedWhisper::ManagedWhisper(IHttpTransport& http, std::filesystem::path folder)
    : http_(http), external_(http, {}), folder_(std::move(folder)) {}

ManagedWhisper::~ManagedWhisper() {
    std::lock_guard lock(mutex_);
    stop_locked();
}

bool ManagedWhisper::installed() const {
    std::error_code ec;
    return std::filesystem::is_regular_file(folder_ / L"v1.8.6" / L"Release" / L"whisper-server.exe", ec) &&
           std::filesystem::is_regular_file(folder_ / L"ggml-base.bin", ec);
}

void ManagedWhisper::configure(TranscriptionConfig external, bool managed) {
    external_.configure(std::move(external));
    std::lock_guard lock(mutex_);
    if (managed_ == managed) return;
    managed_ = managed;
    if (managed_) start_locked();
    else stop_locked();
}

bool ManagedWhisper::prepare() {
    std::lock_guard lock(mutex_);
    return !managed_ || start_locked();
}

bool ManagedWhisper::start_locked() {
    if (process_ && WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) return true;
    stop_locked();
    if (!installed()) return false;
    const auto exe = folder_ / L"v1.8.6" / L"Release" / L"whisper-server.exe";
    const auto model = folder_ / L"ggml-base.bin";
    const auto port = loopback_port();
    if (!port) return false;

    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        if (job) CloseHandle(job);
        return false;
    }
    const bool english = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ENGLISH;
    const wchar_t* language = english ? L"en" : L"auto";
    auto command = L"\"" + exe.wstring() + L"\" --host 127.0.0.1 --port " + std::to_wstring(port) +
        L" --inference-path /v1/audio/transcriptions --model \"" + model.wstring() +
        L"\" --no-gpu --threads 4 --language " + language;
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION child{};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, exe.parent_path().c_str(), &startup, &child)) {
        CloseHandle(job);
        return false;
    }
    const bool started = AssignProcessToJobObject(job, child.hProcess) &&
                         ResumeThread(child.hThread) != static_cast<DWORD>(-1);
    CloseHandle(child.hThread);
    if (!started) {
        TerminateProcess(child.hProcess, 1);
        CloseHandle(child.hProcess);
        CloseHandle(job);
        return false;
    }
    job_ = job;
    process_ = child.hProcess;
    pid_ = child.dwProcessId;
    port_ = port;
    log::info(english ? "local Whisper Base started (English)" : "local Whisper Base started (language auto)");
    return true;
}

void ManagedWhisper::stop_locked() {
    if (job_) CloseHandle(job_);
    if (process_) CloseHandle(process_);
    job_ = nullptr;
    process_ = nullptr;
    pid_ = 0;
    port_ = 0;
}

TranscriptionResult ManagedWhisper::transcribe(std::span<const std::uint8_t> wav, std::stop_token stop) {
    DWORD pid = 0;
    unsigned short port = 0;
    bool managed = false;
    {
        std::lock_guard lock(mutex_);
        managed = managed_;
        if (managed) {
            if (stop.stop_requested()) return unavailable("Transcription was cancelled.");
            if (!start_locked()) return unavailable("Local Whisper could not start. Use Set up local Whisper in the Buddy tray menu.");
            pid = pid_;
            port = port_;
        }
    }
    if (!managed) return external_.transcribe(wav, stop);
    const auto base = "http://127.0.0.1:" + std::to_string(port);
    for (int attempt = 0; attempt < 40 && !stop.stop_requested(); ++attempt) {
        {
            std::lock_guard lock(mutex_);
            if (!managed_ || pid != pid_ || WaitForSingleObject(process_, 0) != WAIT_TIMEOUT)
                return unavailable("The local Whisper helper stopped.");
        }
        if (owns_listener(pid, port)) {
            HttpRequest health;
            health.method = "GET";
            health.url = base + "/health";
            health.connect_timeout_ms = 250;
            health.idle_timeout_ms = 350;
            const auto response = http_.send(health, {}, stop);
            if (response.outcome == HttpOutcome::Completed && response.status == 200 && owns_listener(pid, port)) {
                LocalTranscriber whisper(http_, {base + "/v1", "whisper-1"});
                return whisper.transcribe(wav, stop);
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
    }
    return unavailable(stop.stop_requested() ? "Transcription was cancelled." : "Local Whisper did not become ready.");
}

} // namespace buddy
