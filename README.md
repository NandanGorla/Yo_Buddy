# Buddy

Buddy is a native Windows AI companion that sits next to your cursor. Open Buddy from the
tray to type a question, or use the voice shortcut to speak. Ask Buddy to draw what it is explaining. Your chat model supplies the lesson and Buddy draws it on a floating canvas beside your work.

The longer-term goal is a tutor that can see the screen, listen, draw on top of other apps and
guide you through them step by step. **Most of that is not built yet.** See
[Status](#status) for exactly what works today.

Buddy is an independent project. It is inspired by HeyClicky but is **not affiliated with,
endorsed by, or derived from HeyClicky**, and contains none of its code or assets.

**Choose your chat provider.** Buddy connects to a model server you run or a cloud provider
with your API key. Kokoro narrates locally by default. You can also choose an ElevenLabs voice for the same chat model.

| Drawing canvas | Main window | Settings |
|---|---|---|
| ![The floating mentor showing a pointer and its target](docs/screenshots/floating-panel.png) | ![Window capture and a sample pointer walkthrough](docs/screenshots/main-window.png) | ![A live lesson preview above the five theme choices](docs/screenshots/settings.png) |

The [two-step preview](docs/screenshots/pointer-walkthrough.gif) pairs the running drawing canvas with sample code. It was exercised with a local test reply.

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
| M5b JetBrains editor-context plugin | Deferred |
| M5c User-requested desktop actions | Planned |
| M6 Narrated 2D and 3D drawings and interactive examples | Model-directed diagrams, narrated steps and rotatable wireframes implemented. The interactive code sandbox is planned. |
| M7 Model router | Not started |
| M8 Theme UI and polish | Five theme presets, settings navigation and floating walkthrough implemented. Onboarding and the edge workbench remain open. |
| M9 Rider profile | Not started |
| M10 Installer and packaging | Not started |

What works today:

- A tray icon with Open, Settings, Mute and Quit. One instance at a time. Starts hidden.
- A configurable voice shortcut. The default is `Alt+Shift+Space`. Hold it to record,
  then release to transcribe. A quick tap keeps recording until the next press.
- Text chat with streamed replies, Markdown and code blocks in the main window.
- Choose Graphite, Daylight, Tidepool, Plum or High Contrast under **Settings → Appearance**. Both windows and the lesson drawing follow the theme. Window and lesson transitions respect the Windows animation preference.
- Choose **Open drawing canvas** from the tray to sketch with your mouse or pen. A supported pointer lesson opens the canvas automatically. Use **Previous**, **Next**, and **Replay** there or in the main window. Your ink stays on the canvas when you hide and reopen it during the session.
- API keys stored in Windows Credential Manager.

Known gaps, stated plainly:

- The owner confirmed a text reply from OpenAI. Screenshot input through that account and other real-provider acceptance checks remain open. Automated chat tests use scripted replies.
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

## Try an illustrated explanation

Type or speak any of these prompts with a chat model connected.

- “Draw a right triangle with legs 5 and 12. Explain the third side.” Then ask “Double both legs and update the labels.”
- “Diagram how a click travels through an event queue to a handler.”
- “Draw a rotatable tetrahedron and label its local axes.” Use the rotation buttons on the canvas to inspect it.

The model supplies short explanations and drawing instructions. Buddy renders lines, paths, arrows, boxes, circles, labels and projected 3D wireframes. It can lay out process stages and calculate a right triangle's proportions and hypotenuse. Replay, stepping and turning the current wireframe are local operations. A follow-up question sends the current scene to the chat model. A failed drawing can trigger one additional model request. The selected model determines the content and accuracy of an explanation.

## Try a narrated pointer lesson

With your chat provider running, send these two messages in the main chat.

1. `Explain this: int apples = 3, pears = 5; int* p = &apples;`
2. `p = &pears; *p = 8;`

The first drawing shows where `p` points. On the follow-up, the arrow moves to
`pears` while its value is still 5. The following step changes it to 8. Your selected voice
narrates each step. Pause, replay, step backward or forward, or dismiss the
drawing from the canvas or main chat. When muted, use **Next** to advance. Replay uses the saved
step locally.

This lesson supports one integer pointer, up to four named integer variables,
address assignments and literal writes through the pointer. For a general
pointer question Buddy can also draw a supported example from the model's
reply. Other code continues through ordinary chat.

## See the ring and hear Buddy

Open **Settings → Capture → Overlay diagnostics → Show Buddy**. A ring follows the pointer on its monitor
and stays visible after a voice session ends. **Draw demo** opens the canvas with an arrow between a circle and a rectangle. **Clear** removes the demonstration. Check the physical display when testing capture exclusion.

Buddy starts Kokoro automatically for captions, chat and voice previews. Heart (US English)
comes with the app and works offline on first launch. Open **Settings → Voice → Speech output**,
select one of the 28 US or UK English voices, then choose **Download and use** or **Use voice**.
Each additional voice downloads once (510 KiB). **Preview saved voice** uses the same
narrator as chat. **Last playback** shows which voice spoke and the time to start playback. Buddy starts warming Kokoro when you open chat or begin recording. It also warms the voice on an accepted chat request, plays completed sentences and prepares the next known lesson step during playback. Downloaded voices are stored
in your Buddy profile under `kokoro-v1`. [Kokoro voice catalog](https://huggingface.co/hexgrad/Kokoro-82M/blob/main/VOICES.md)

For streamed speech, choose **Settings → Voice → Speech output → ElevenLabs (online)**.
Enter your ElevenLabs API key and choose **Save key and load voices**. Pick an account
voice or paste its voice ID, choose **Use ElevenLabs voice**, then **Preview saved voice**.
A restricted key needs Text to Speech access, plus Voices read access for the picker.
Previews and new narration use your ElevenLabs credits. **Last playback** includes
the time from starting the speech request to handing the first audio to Windows.
You can switch back by choosing **Kokoro (on this PC)** and **Use voice**.
[ElevenLabs voice API](https://elevenlabs.io/docs/api-reference/voices/search)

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
- Recorded audio goes to the configured loopback transcription service. With Kokoro, narration stays on
  this PC and additional voice packs come from Hugging Face. Choosing ElevenLabs sends the text to be
  spoken and the selected voice ID to ElevenLabs, even when a local model handles chat.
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
