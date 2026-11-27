# Buddy

Buddy is a native Windows AI companion that sits next to your cursor. Open Buddy from the
tray to type a question, or use the voice shortcut to speak. Replies stream into the chat.

The longer-term goal is a tutor that can see the screen, listen, draw on top of other apps and
guide you through them step by step. **Most of that is not built yet.** See
[Status](#status) for exactly what works today.

Buddy is an independent project. It is inspired by HeyClicky but is **not affiliated with,
endorsed by, or derived from HeyClicky**, and contains none of its code or assets.

**Choose your chat provider.** Buddy connects to a model server you run or a cloud provider
with your API key. Buddy narrates replies locally with its bundled Kokoro CPU engine.

| Floating panel | Main window | Settings |
|---|---|---|
| ![The floating panel showing a streamed answer](docs/screenshots/floating-panel.png) | ![The main window showing a chat](docs/screenshots/main-window.png) | ![The settings page](docs/screenshots/settings.png) |

The screenshots show replies from the bundled mock server, not from a real model.

## Status

Early development. The project ships as source while installer work is pending.

| Milestone | State |
|---|---|
| M0 Plan and environment audit | Done |
| M1 App skeleton: Win32 host, WebView2 UI, themes, provider interface, OpenAI-compatible client | Built |
| M1.5 Companion shell: tray icon, single instance, global hotkey, floating panel | Built |
| M2 and M2b Local servers and native Anthropic adapter | Built, real-provider checks pending |
| M3 Voice: push-to-talk, speech-to-text, text-to-speech | Implemented, listening and microphone checks pending |
| M4 Screen overlay, screen capture, on-screen drawing | Implemented, capture and display checks pending |
| M5a Element grounding and step-by-step guidance | Prototype, integration pending |
| M5b Rider integration (plugin) | Not started |
| M5c User-requested desktop actions | Planned |
| M6 Narrated 2D and 3D drawings and interactive examples | Planned |
| M7 Model router | Not started |
| M8 Theme UI and polish | Not started |
| M9 Rider profile | Not started |
| M10 Installer and packaging | Not started |

What works today:

- A tray icon with Open, Settings, Mute and Quit. One instance at a time. Starts hidden.
- A configurable voice shortcut. The default is `Alt+Shift+Space`. Hold it to record,
  then release to transcribe. A quick tap keeps recording until the next press.
- Text chat with streamed replies, Markdown and code blocks, in the panel and the main window.
- Light and dark themes from JSON files, switchable at run time.
- API keys stored in Windows Credential Manager.

Known gaps, stated plainly:

- **It has only been tested against a mock server.** No request has yet been made to a real
  provider from this code. The Anthropic endpoint was checked against Anthropic's documentation.
- The OpenAI entry has no default model: you type the model id yourself.
- Real voice quality, end-to-end guidance and multi-display pointing are pending owner checks.
- Tested on one machine: Windows 11, one display at 125 % scale. Windows 10, multiple monitors,
  mixed DPI and other GPU vendors are untested. Pressing the hotkey for real, and dragging or
  resizing the panel with the mouse, were not covered by the automated checks.

[STATUS.md](STATUS.md) has the full record: decisions, what was tested and how, and the list of
untested paths. [TESTING.md](TESTING.md) is the consolidated end-to-end checklist for final
owner testing. [PROJECT.md](PROJECT.md) is the design brief.

## Build from a clean machine

Requirements:

- Windows 10 or 11, x64.
- **Visual Studio 2026 Build Tools** (or Visual Studio) with the *Desktop development with C++*
  workload. Make sure these components are ticked: *C++ CMake tools for Windows* and
  *vcpkg package manager*. Only the 2026 Build Tools (MSVC 14.51) have been tried.
- **Git**.
- The **Microsoft Edge WebView2 Runtime**. It is part of Windows 11. On Windows 10, install the
  Evergreen runtime from Microsoft.
- An internet connection for the first build, which downloads the dependencies listed in
  `vcpkg.json` (a few minutes).

Steps, from a normal Command Prompt:

```bat
git clone https://github.com/NandanGorla/Yo_Buddy
cd Yo_Buddy
scripts\build.cmd
```

That configures, builds and runs the unit tests for the debug preset. For an optimised build use
`scripts\build.cmd release`. Add `notest` to skip the tests.

The script finds Visual Studio and its bundled vcpkg by itself. In CLion or Visual Studio, open
the folder and choose the `msvc-debug` or `msvc-release` CMake preset instead.

The web UI in `ui/` is plain HTML, CSS and JavaScript. It has no build step and needs no Node.js.

## Run

```bat
build\msvc-release\buddy.exe
```

1. On first run the main window opens. Later runs start in the tray.
2. Open **Settings**, pick a provider, and paste your API key. For OpenAI, also type a model id.
3. For typing, choose **Open** in the tray. For voice, configure the transcription server,
   hold `Alt+Shift+Space` while speaking and release to send. **Cancel voice** discards a recording.
4. Quit from the tray icon's menu. Closing the window only hides it.

To try it without an API key, start the mock server that is built alongside the tests:

```bat
build\msvc-debug\buddy_mock_server.exe --port 8765
```

Then in Settings choose **Local server**, set the endpoint URL to `http://127.0.0.1:8765/v1`, and enter
any model name. The mock server returns canned replies.

Buddy keeps its data in `%LOCALAPPDATA%\Buddy` (settings, a log, the WebView2 profile). Deleting
that folder resets it. API keys are separate: remove them in Settings or in Windows Credential
Manager, where new entries appear as `Buddy/apikey/<provider>/<origin>`. After upgrading
from provider-only key storage, save your key once for the intended server. The old entry
can be removed in Credential Manager.

## See the ring and hear Buddy

Open **Settings → Overlay diagnostics → Show Buddy**. A ring follows the pointer on its monitor
and stays visible after a voice session ends. **Draw demo** adds an arrow, a rectangle and a
pulse. **Clear** dismisses them. Check the physical display when testing capture exclusion.

Buddy starts Kokoro automatically for captions, chat and voice previews. Heart (US English)
comes with the app and works offline on first launch. Open **Settings → Speech output**,
select one of the 28 US or UK English voices, then choose **Download and use** or **Use voice**.
Each additional voice downloads once (510 KiB). **Preview saved voice** uses the same
narrator as chat. **Last playback** shows which voice spoke. Downloaded voices are stored
in your Buddy profile under `kokoro-v1`. [Kokoro voice catalog](https://huggingface.co/hexgrad/Kokoro-82M/blob/main/VOICES.md)

Keep the `kokoro/` folder next to `buddy.exe` when copying a build. CMake obtains and
verifies the shared CPU model and runtime on the first configure and caches both archives
in `build/kokoro-cache/`. An offline build can seed that cache with the two pinned archives
listed in [the build configuration](cmake/Kokoro.cmake).

## Privacy

- Chat sends the typed or transcribed question, conversation history and a system prompt to the
  configured chat endpoint. An approved screenshot belongs to the typed draft in the window
  where you reviewed it. **Remove** discards it. Voice questions use text only.
- Window capture is the default. Choosing **Entire screen** can include other visible windows.
  Review the pixels before approving. Window exclusions use the target's title and process.
- Recorded audio goes to the configured loopback transcription service. Kokoro synthesizes replies on this PC. Choosing a new
  voice requests only its public pack from Hugging Face. The lesson text stays local to narration.
- API keys are scoped to the provider and the server's scheme, hostname and port. Save a new
  endpoint in Settings before editing its key. Returning to a previously configured server
  makes its stored key available again.
- Buddy keeps its diagnostic log on your PC.
- **The UI cannot reach the network.** All requests are made by the native host; the web UI is
  blocked from making any.
- Conversations are kept in memory only and are gone when Buddy quits.

## Repository layout

```
src/core/        protocol, settings, themes, hotkey and placement logic (no Windows headers)
src/providers/   chat provider interface and the OpenAI-compatible client
src/platform/    WinHTTP transport, Credential Manager, known folders
src/webhost/     the WebView2 control and its lock-down
src/app/         the Win32 host: tray, hotkey, main window, floating panel
ui/              the web UI, with vendored libraries under ui/vendor/
themes/          theme files
tests/           unit tests and the mock server
spikes/          throw-away experiments kept for the record (not built by default)
```

## License

Buddy is released under the MIT License: see `LICENSE`.
Third-party components and their licenses are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
