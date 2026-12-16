# Buddy status

**16 December 2026** · [Next work and release gates](docs/planning/RELEASE_ROADMAP.md#mentor-implementation-order) · [Test checklist](TESTING.md) · [Engineering history](docs/verification/HISTORY.md)

This is the current implementation record. Only the owner accepts a release. The [decisions below](#decisions) take precedence over older prompts and dated reports.

## Milestones

| Area | Implemented and verified | Still open |
| --- | --- | --- |
| M0 · Planning | [Environment and API audit](docs/verification/HISTORY.md#dev-environment-2026-11-14) approved on 14 November. | Recheck versions when changing dependencies. |
| M1, M1.5 · Shell | Tray, single instance, WebView2 chat, shortcut and floating canvas. | Physical hotkey, drag, resize and focus checks under M1.6. |
| M2, M2b · Providers | Local servers, OpenAI-compatible streaming and native Anthropic adapter. Owner confirmed OpenAI text. Local Gemma exercised in drawing tests. | Real provider image, error and Stop checks. |
| M2.1 · Drawing accuracy | [Gemma results](docs/verification/m2.1/2026-12-15/report.md) went from 1/5 to 4/5. The remaining search case and its reverse passed after a label fix. Both extra ranges passed. | Preserve failures and retry counts. The muted run does not establish narration quality or accuracy on unseen subjects. |
| M3 · Voice | WASAPI, [local Whisper setup](docs/verification/HISTORY.md#managed-local-whisper-6-december-2026), Kokoro and optional ElevenLabs. | Physical microphone, elevated windows, interruption timing and listening checks. |
| M4 · Capture | Window and monitor picker, preview, attachment approval and native overlay. [One window at 125%](docs/verification/HISTORY.md#window-capture-check-16-december-2026) matched all 21,364 sampled pixels. | [M4.1 checks](TESTING.md#capture-isolation-and-region-checks) cover whole-monitor exclusion, preview-to-send equality, protected content and display changes. |
| M5a · Guidance | Manual Next and model-directed pointing. [Synthetic speech](docs/verification/natural-pointing-2026-12-06/report.md) and [local model fixtures](docs/verification/ai-directed-pointing-2026-12-12/report.md) cover different parts of the path. | Real taskbar and microphone checks, region selection, OCR and vision, measurements in everyday apps. |
| M6 · Lessons | Validated model drawings, pointer steps, vector projection, rotatable cube, selected-axis follow-ups and local replay. | New subjects, synchronized narration, offline saved lessons and interactive sandbox. |
| M8, M8.1 · Desktop | Five themes, settings, freehand ink, reduced motion and the [tested activity arbiter](docs/verification/HISTORY.md#full-roadmap-implementation-checkpoint-6-december-2026). | Connect the feed to the UI. Onboarding, theme editing, startup options and the workbench remain open. |

The [milestone directory](docs/planning/RELEASE_ROADMAP.md#milestone-directory) tracks work outside this table, including deferred items. No later milestone is accepted by implication.

## Known issues

- Some applications and taskbars expose few usable Windows accessibility controls. The opt-in desktop checks have lost foreground or failed to verify an icon. A successful synthetic selection cannot establish where the ring lands on a real taskbar.
- Rejecting Buddy as a window target does not prove that an entire monitor image omits the main window, panel and captions.
- The first commit included IDE metadata. See the [release preparation record](docs/verification/HISTORY.md#release-preparation-2026-11-15) before distribution.

## UNTESTED

The test laptop and tool versions are recorded in the [environment audit](docs/verification/HISTORY.md#dev-environment-2026-11-14). In addition to the open checks above, coverage is incomplete for the following.

- Windows 10 22H2, other Windows 11 builds, Intel graphics, discrete-only desktops, multiple physical monitors, mixed DPI and hot-plug.
- Ollama, LM Studio, a real local vision capability probe and shutting down the server mid-answer.
- Non-English speech and OCR. Physical keyboard and mouse checks need owner input.

## Decisions

| ID | Decision |
| --- | --- |
| D1 | Use C++20, Win32, CMake and vcpkg manifest mode. The earlier Rust/Tauri scaffold was retired. |
| D2 | Users manage **chat** models and servers. Bundled Kokoro and opt-in local Whisper are separate speech components. |
| D3 | Use bundled WebView2 pages. The C++ host owns all network calls. |
| D4 | Target x64 Windows 11, with Windows 10 22H2 on a best-effort basis. Distribute by direct download first. |
| D5 | Detect or probe model capabilities. Keep unknown capabilities explicit. |
| D6 | Avoid large dependency builds from source through vcpkg. |
| D7 | Use the default MSVC toolset. Pin only for a documented problem. The original build used 14.51. |
| D8 | M2 requires the existing llama-server and a mock. Ollama and LM Studio are additional coverage. |
| D9 | Compare Inno Setup and WiX at M10. Defer JDK and Gradle until M5b. |
| D10 | The initial OpenAI-compatible client served OpenAI, Anthropic compatibility and local models. M2b added the native Anthropic adapter. |
| D11 (P1) | Probe llama-server on 9931 and 8080. |
| D12 (P2) | Use RegisterHotKey with MOD_NOREPEAT for press and poll GetAsyncKeyState only while recording. Keep the toggle fallback and check elevated apps. |
| D13 (P3) | Evaluate Windows recognition separately. Transcription is independent of the chat provider. |
| D14 (P4) | Provide grounding beyond UI Automation and measure each layer per app. |
| D15 (P5) | Require an explicit capture and reviewed destination. Apply default password-manager and user exclusions. Sensitive-field protection is best effort. |
| D16 (P6) | WinHTTP with automatic proxy detection, TLS validation, streaming and cancellation. Use nlohmann-json, Catch2 and cpp-httplib mocks. |
| D17 (P7) | Restrict WebView2 to the bundled origin. Block external requests, navigation, pop-ups and permissions. Disable DevTools and the default context menu in Release. Preserve these restrictions for M6. |
| D18 | Current decisions here override milestone prompts. |
| D19 | Separate screen guidance (M5a) from direct IDE context (M5b). App profiles can work without the plugin. |
| D20 | M1.5 covers the companion shell. Automated UI input is limited to Buddy-owned windows. |
