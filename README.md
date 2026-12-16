# Buddy

Buddy is a native Windows AI companion that sits next to your cursor. Open Buddy from the
tray to type a question, or use the voice shortcut to speak. Ask Buddy to draw what it is explaining. Your chat model supplies the lesson and Buddy draws it on a floating canvas beside your work.

Buddy is an independent project. It is inspired by HeyClicky but is **not affiliated with,
endorsed by, or derived from HeyClicky**, and contains none of its code or assets.

**Choose your chat provider.** Buddy connects to a model server you run or a cloud provider
with your API key. Kokoro narrates locally by default. You can also choose an ElevenLabs voice for the same chat model.

| Drawing canvas | Main window | Settings |
|---|---|---|
| ![The floating mentor showing a pointer and its target](docs/screenshots/floating-panel.png) | ![Window capture and a sample pointer walkthrough](docs/screenshots/main-window.png) | ![A live lesson preview above the five theme choices](docs/screenshots/settings.png) |

The [two-step preview](docs/screenshots/pointer-walkthrough.gif) pairs the running drawing canvas with sample code. It was exercised with a local test reply.

## Status

Buddy is available as source. The tray, streamed chat, local transcription, narration, floating drawing canvas and screen capture are implemented. Pointing and manual guidance are experimental. Coverage depends on which controls Windows exposes. Real microphone, provider and multi-display checks remain open.

| I want to… | Start here |
| --- | --- |
| Build and use Buddy | [Build](#build-from-a-clean-machine) · [Run](#run) · [Try a lesson](#try-an-illustrated-explanation) · [Privacy](#privacy) |
| Check what works | [Current status and limitations](STATUS.md) · [Test checklist](TESTING.md) · [Earlier results](docs/verification/HISTORY.md) |
| Understand the design | [Project brief](PROJECT.md) · [Engineering decisions](STATUS.md#decisions) · [Technology evaluation](docs/planning/TECHNOLOGY_EVALUATION.md) |
| Find the next milestone | [Release roadmap and implementation briefs](docs/planning/RELEASE_ROADMAP.md#mentor-implementation-order) |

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
2. In **Settings**, choose a local endpoint and model or a cloud provider and key. Enter the model ID for OpenAI.
3. For typing, choose **Open** in the tray. For voice, choose **Set up local Whisper** in the tray, or accept the prompt the first time you try the voice shortcut. [Voice controls](#voice-and-drawing-lessons) cover interruption and cancellation.
4. Quit from the tray icon's menu. Closing the window only hides it.

The default voice shortcut is `Alt+Shift+Space`. Hold it to record and release to transcribe. A quick tap keeps recording until the next press. You can change the shortcut in Settings. The main window streams Markdown and code blocks.

Choose **Settings → Appearance** for Graphite, Daylight, Tidepool, Plum or High Contrast. Both windows and the lesson drawing follow the theme and the Windows animation preference.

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

Choose **Open drawing canvas** from the tray to sketch with a mouse or pen. Your ink survives hiding and reopening the panel during the session. Choose **Examples** to try either lesson without a model.

- In **2D vector projection**, press **Next** to see the horizontal projection and the perpendicular component that completes the vector.
- In **3D cube axes**, turn the cube with the arrow buttons. Watch local X and Z turn with the cube while the world axes stay fixed. **Replay** keeps the current angle.

To ask about a specific arrow, choose **Pick axis → Local X**, then turn the cube. With a chat model connected, type or say “Why did that one move?” Buddy includes your selection and the current cube pose with the question. Choose **Pick axis** again to clear the selection. The selector locks while Buddy answers. A related explanation keeps the cube in place. An unrelated or text-only answer clears the lesson when it contains no drawing.

Type or speak any of these prompts with a chat model connected.

- “Draw a right triangle with legs 5 and 12. Explain the third side.” Then ask “Double both legs and update the labels.”
- “Diagram how a click travels through an event queue to a handler.”
- “Draw a rotatable tetrahedron and label its local axes.” Use the rotation buttons on the canvas to inspect it.

Buddy draws shapes, labels, sequences, ranges, cycles and projected wireframes from model instructions. It can calculate a right triangle’s proportions and hypotenuse. Long captions scroll below the drawing. Step, replay and rotation controls run locally. A follow-up can send scene context to the model. An invalid drawing in a typed answer can trigger one repair request. Try the [five drawing questions](tests/fixtures/general-drawing.json) to check your model’s accuracy.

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

## Try single-step cursor pointing

1. Choose your chat provider in **Settings**. For local pointing, choose **Local server** and use a trusted server.
2. Keep the target app visible and say “Point at Display” with the voice shortcut. You can also type `/point Display` in Buddy. Typing temporarily takes focus and Buddy hands it back on submission.
3. Buddy checks visible controls in the active app, then the taskbar. Say “Point at Obsidian on the taskbar” to skip the app. Reveal a hidden taskbar first. Some apps expose no supported controls.
4. Buddy marks a verified target briefly without clicking or moving the mouse. The ring then resumes following if enabled. Switching apps or typing `/point stop` clears the cue.

For ambiguous questions like “Where is Paris?” or “Where is the new chat button?”, Buddy first sends the question alone to decide whether desktop help is needed. An explicit “Point to…” or `/point` skips that decision. For pointing, the selected provider receives the goal and permitted control labels. Screenshots and edit-field contents stay out of these requests.

## Voice and drawing lessons

Ask a question with the voice shortcut while chat is closed. Starting a recording interrupts playback. If the model is still working, Buddy queues the new spoken question, lets the current answer finish in chat and speaks only the latest reply. Changing the provider clears queued questions.

**Cancel voice** is in the tray menu and beside **Capture** in chat. The chat button hides when muted and idle. It stops recording, transcription, playback and pending voice requests, including queued questions. Use **Stop** to cancel a typed request.

## Manual guidance preview

With the target app in front, say “Guide me through Display, then Scale.” Name the exact controls you want to find, in order. Buddy points to one visible control at a time. Make the change yourself, then say “Next step”; if Buddy couldn’t find it, “Next step” retries that same control. “Stop guide” exits. This preview uses Windows control labels only: it does not click, take screenshots, infer steps, or verify that you made a change.

## Local Whisper for voice input

Buddy can install the official Windows x64 Whisper helper and a pinned Whisper Base model after you opt in. It reuses the verified model from the known local cache when available. The installer verifies both SHA-256 checksums. No administrator access or Windows startup entry is needed.

Once enabled, Buddy starts Whisper on a private loopback port when Buddy opens, uses it only for speech-to-text, and stops it when Buddy exits. On English-language Windows, managed Whisper transcribes in English rather than guessing the language of each short clip. Wait for the listening ring before speaking, and release after finishing. Kokoro and your chat model are unchanged. To switch back to an external localhost speech server, enter its URL and model in Settings and choose **Use this external local server**.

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
