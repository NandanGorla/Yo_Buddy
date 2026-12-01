# Buddy: milestones and prompts

Last updated: 2026-12-01

How to use this file: start a fresh agent session per milestone and paste that milestone's prompt. Every prompt begins with "Read PROJECT.md and STATUS.md". STATUS.md wins over a prompt wherever they conflict. After each milestone, do the manual checks, then commit and tag it (`git tag m2`, and so on).

How to update it: when a decision changes (in STATUS.md or PROJECT.md), edit the affected prompts here, then update the status table and the "Last updated" date. If a milestone is split or inserted, give it a new ID (like 1.5 or 5a) instead of renumbering, so STATUS.md stays matched.

## Status and order

The first end-to-end demo pairs a typed question with a narrated drawing. A pasted C++ snippet gives M6 a known input while M4 and M5a work on locating real screen elements. The next demo uses the same lesson controls on a selected region in Unreal. M5c desktop actions depend on reliable targeting.

| ID | Milestone | Effort | Status |
|----|-----------|--------|--------|
| M0 | Plan, environment audit, verification | high | done |
| M1 | Skeleton, WebView2 UI, themes, first cloud backend | medium | done |
| M1.5 | Companion shell: tray, hotkey, floating panel | medium | done |
| M2 | Local endpoint connector | medium | done |
| M2b | Native cloud adapters | medium | done |
| M4 | The real overlay: capture, drawing, buddy, captions | high | implementation complete; owner checks pending |
| M5a | Grounding and the guidance loop | high | prototype, UI wiring and app measurements pending |
| M3 | Voice | medium | code complete; owner checks pending |
| M5b | JetBrains editor-context plugin | medium | Deferred until the owner needs direct IDE context |
| M5c | User-requested desktop actions | medium | planned |
| M6 | Narrated 2D and 3D lessons and sandboxed visuals | medium | First narrated 2D pointer lesson implemented. Vector, 3D and sandbox work remain planned. |
| M7 | Router | high | not started |
| M8 | Polish and onboarding | low | Five shared themes, settings sections, a floating drawing canvas with freehand ink, and reduced-motion support implemented. Theme editing, onboarding, startup options and the edge workbench remain open. |
| M9 | App profiles and tutor behavior | medium | not started |
| M10 | Installer and release | medium | not started |

Effort is a suggestion for tools that let you set a reasoning or effort level. Use high only where the work is hard or risky.

## Product references and delivery order

| Order and milestone | Reference and feature | What the owner should be able to do |
|---|---|---|
| 1 · M3 + first M6 lesson | [HeyClicky](https://www.heyclicky.com/changelog) and [OpenClicky](https://github.com/prasanthsasikumar/openclicky/blob/main/docs/draw-stage.md) · drawings timed to speech | Paste a pointer example, choose a local narrator and hear one clear sentence per change. Ask to reassign the pointer. The existing arrow moves to the variable named in the follow-up. Interrupt mid-sentence or replay the saved step locally. |
| 2 · M4, M5a, M9 | [Hitodama](https://hitodama.in/legal/privacy/) · circle a region. HeyClicky · app-specific walkthroughs | Circle a Blueprint node, review the crop, and ask about it. Return to the same node for the next instruction. Detect the requested change before advancing and offer a manual Next when the change cannot be observed. Start with Unreal and Rider. |
| 3 · M6 | HeyClicky and OpenClicky · 3D explanations that accept follow-up questions | Ask for a cube with local and world axes. Rotate it, identify a specific labelled axis from the panel, then ask why it moved. Map the follow-up to that axis in the existing scene. Keep the editor usable underneath. |
| 4 · M5c | Hitodama · carry out a requested desktop step | Move from an explanation to an explicit “do this step” request. Name the target, perform one supported action, and show its observed result. Stop when the target changes. |
| 5 · M8 | [Glance](https://glancepc.com/en/) · edge workbench, quick look and pinning | Bring up the lesson from the screen edge, preview a reference file, pin a note, replay a step, then return focus to the editor. Evaluate file staging, quick-launch shortcuts and a CPU/GPU readout with Gemma and Unreal running after the lesson workflow works. |

[Handy](https://github.com/cjpais/Handy) is an optional M3 input path alongside the first lesson. Dictate a symbol name into the focused composer, correct it and send it through the same drawing path as typed text.

## Standing rules (copy into PROJECT.md once, at the end of "Working rules")

```
## Standing rules (apply to every milestone)
- STATUS.md wins over a milestone prompt where they conflict. Do only what the milestone asks, and ask before large changes.
- Never commit or push. The owner commits after checking.
- Automated UI testing may only interact with Buddy's own windows. Never send input to, minimise, move, or change settings of any other window, and never change the desktop theme or other system settings.
- Model output is hostile: sanitize it before it reaches the DOM or the overlay. All network calls come from the C++ host, never from the web UI.
- Privacy is best-effort. Never write or imply that password fields or sensitive content are "never" captured. Capture happens only on explicit user action.
- Don't claim anything works unless you ran it. Keep an UNTESTED list.
- Open-source repo: don't copy code from other projects without checking its license, and record every new dependency and vendored file in THIRD_PARTY_NOTICES.md.
- At the end of each milestone, update STATUS.md (checklist, decisions, known issues, UNTESTED) and list the manual checks the owner should do.
```

## Completed milestones (reference only)

### M2: Local endpoint connector (effort: medium)

Before running: start llama-server yourself with the model and its projector file. Check `llama-server --help` for the GPU-offload flag on your build.

```
Read PROJECT.md and STATUS.md. Milestone 2: local endpoint connector. First verify the default ports and capability-reporting APIs of Ollama, LM Studio, and llama.cpp's llama-server in their current docs.
- Reuse the OpenAI-compatible client from M1 for transport and add an explicit Local server provider on top. Do not auto-select or auto-configure a local server.
- Add a Local server provider option with a localhost URL field (default `http://127.0.0.1:9931/v1`) and a model-name field. Local providers do not require an API key.
- Keep model-list and server-specific capability probing available for diagnostics, but the normal settings flow asks the user for the endpoint and model. Add a "Test model" button that sends a tiny test image.
- Stream the typed and spoken conversation into the main window. Send illustrated steps to the floating drawing canvas.
- Handle: server not running (clear message plus a link to install Ollama or LM Studio, never a download), a slow first request while a model loads, a model unloaded mid-session, context overflow, empty replies (report them clearly), and dropped streams.
- "Local" means loopback only. Warn on any other host and treat it as remote for privacy.
- Settings UI for endpoint and model.
- Tests: a mock OpenAI-compatible server covering every error case. Then run against the llama-server on this PC (I'll start it with the Gemma 4 12B model and its projector). Don't install Ollama or LM Studio.
```

Check by hand: select Local server, enter the localhost URL and model, and save it. Ask something with the hotkey and watch it stream from the local model. "Test model" reports whether vision works. Quit llama-server mid-answer and confirm Buddy shows a clear message instead of freezing. If replies come back empty, it may be Gemma 4's thinking mode (disable it or raise the max-token limit).

## Upcoming milestones
### M2b: Native cloud adapters (effort: medium)

```
Read PROJECT.md and STATUS.md. Milestone 2b: native cloud adapters. Verify everything in the current docs first.
- Bind credentials in Credential Manager to the provider and canonical origin. Exercise endpoint changes and legacy keys with dummy values before a real-provider check.
- A native Anthropic Messages API adapter on the provider interface: streaming, image input, error handling (rate limits, overload, invalid key), cancel, and sensible timeouts. It replaces use of Anthropic's OpenAI-compatibility endpoint, which Anthropic describes as test-only. Keep the OpenAI-compatible client for OpenAI, other compatible providers, and local servers.
- Check whether Google's Gemini API is best reached through its OpenAI-compatible endpoint or needs a native adapter, and report. Build it only if it's small.
- Settings: pick a provider, enter the key (Credential Manager), and choose a model from a list or type one. Don't hardcode model names; verify current ones in the docs and keep them in a config file I can edit.
- Tests: each adapter against a mock server, including malformed streams and error responses. If I give you a key, run one real call per adapter; otherwise list them UNTESTED.
```

Check by hand: a real call with a dedicated, low-limit key; a wrong key; Stop mid-stream.

### M4: The real overlay (effort: high)

```
Read PROJECT.md and STATUS.md. Milestone 4: the real overlay.
- Follow up on the November 24 review. Attach the approved window or region image to its draft. Show both model and endpoint. Another typed or spoken question must not consume it. Capture and encode on a cancellable worker; post results to the UI only for the current request.
- Overlay: a separate Win32 + Direct2D layered window (topmost, click-through, non-activating, tool window) with WDA_EXCLUDEFROMCAPTURE. Correct on high DPI and multiple monitors. Colors come from theme tokens (the host reads the same theme files).
- Capture: Windows Graphics Capture for a monitor or window, returning downscaled frames. Capture only on explicit user action, never in the background. Add a default exclusion list (common password manager windows) and a user-editable exclusion setting. Show a send preview of the screenshot, on by default, before it goes to any non-loopback endpoint.
- Native frame acquisition is implemented in `src/platform/screen_capture.*` with D3D11 staging-copy/downscaling and bounded BGRA8 output. Controller wiring, privacy enforcement, image encoding, preview delivery, editable exclusion settings, pulse animation, Buddy indicator, captions, and debug controls are implemented; overlay debug listeners register during UI initialization, and the Settings panel exposes independent persisted ring, dot, and caption colors. Caption collapse is animated. Debug and Release builds and the non-WinHTTP regression suite pass; manual checks for colors, foreground apps, fullscreen browser video, and high-DPI/focus/CPU behavior passed. Confirming a saved capture is overlay-free and mixed-monitor behavior remain owner checks.
- Drawing commands (arrow, circle, highlight, label, pulse): schema, parser, strict validation that rejects malformed commands without crashing, and animations.
- Buddy indicator: a small, toggleable indicator that follows the mouse, drawn in the Direct2D overlay. Display-only and low CPU. Measure overlay CPU while idle and while animating. Keep the overlay in Direct2D, not WebView2 (see the M1.5 spike).
- Short plain-text answers can appear in a desktop caption. Keep conversation history and code in the main window. Open the floating canvas for illustrated answers.
- A debug panel in the UI that draws hardcoded commands and captions on demand.
- Test over a fullscreen YouTube video in a browser and report flicker, z-order problems, or focus stealing. Confirm the overlay never appears in the app's own captures.
Done when I can trigger arrows, highlights, and captions over any app, ask a question with the hotkey and get a caption, and a captured frame is overlay-free.
```

Check by hand: trigger the debug drawings over several apps. Ask a short question and confirm a caption appears while the drawing canvas stays closed. Try it over fullscreen YouTube. Save a capture and confirm the overlay isn't in it.

### M5a: Grounding and the guidance loop (effort: high)

```
Read PROJECT.md and STATUS.md. Milestone 5a: element grounding and step-by-step guidance, without depending on UIA.
- Offer region selection within the chosen window. Map every local crop and downscaled image back to desktop pixels. Assign IDs once per merged observation. Recheck window, geometry and observation ID before drawing. Use a text explanation when the target has disappeared. Next requests a fresh observation.
- Test a known-text image through Buddy's intended deployment before selecting the OCR packaging approach. Measure control discovery, model selection and final arrow placement separately.
- Make sure the provider interface sends images to both cloud and local providers, and add it where it's missing. Use the best available vision model and report which one.
- Grounding layers, best first: (1) UI Automation where it reports useful elements, (2) OCR text boxes with bounds (try Windows.Media.Ocr first), (3) a vision path for non-text UI (icons, Unreal panels, Blueprint graphs). Assign numbered IDs and draw them on the screenshot sent to the model, so it picks "element 7" instead of guessing pixels.
- Measure, don't assume: build a test set of 20-30 screenshot tasks across CLion/Rider, PyCharm, Unreal Editor, Notepad, and Windows Settings. Report the pointing hit rate per layer and app, propose an acceptance threshold, and say plainly where vision-only pointing is too weak, with mitigations (larger highlight regions, "near here" callouts).
- The guidance loop from PROJECT.md: goal, observe, plan ONE step, show on the overlay with a short caption, detect completion (UIA events, screenshot diff, or a "next" hotkey), repeat. Step schema: element_id, instruction, highlight, expect, why. Validate it, and re-plan if the screen changes unexpectedly.
Done when guidance works end to end on at least two apps and the measurements are in STATUS.md.
```

Check by hand: ask it to guide you through a real task in your IDE and in Windows Settings. Read the hit-rate numbers and decide whether they're good enough to continue.

### M3: Voice (effort: medium)

Kokoro is Buddy's default narrator. Heart is bundled. Settings offers all 28
English voices, verifies each download and remembers the voice for offline use.
Compare Heart with a downloaded voice on the same C++ lesson alongside Gemma.
[Voice catalog](https://huggingface.co/hexgrad/Kokoro-82M/blob/main/VOICES.md)

ElevenLabs Flash v2.5 streams audio for the selected account voice. Compare its
first playback on the user's connection against the identical local Heart preview.
The next playback experiment starts at the first complete sentence, queues subsequent
sentences in order and flushes the queue when interrupted. Measure time to first
audio and check for repeated words at the transition to the completed reply.

Trial Handy as an external dictation app with the Buddy composer focused. Compare
Whisper and Parakeet where available on the same recording, including Unreal
vocabulary such as `UPROPERTY`, `FVector` and Niagara. Count corrections and time
to editable text. Try custom words and distinct shortcuts. Evaluate a review-before-send
option for Buddy's native recorder separately. [Handy](https://github.com/cjpais/Handy)

```
Read PROJECT.md and STATUS.md. Milestone 3: voice. Verify current docs before choosing APIs.
- Preserve the voice binding on upgrade and provide a separate way to open the drawing canvas. Offer explicit hold and toggle modes. In hold mode never latch on an uncertain release. Test normal and elevated foreground windows.
- Add a voice preview using the same speech path as a real reply. Identify the engine and voice actually used when playback starts. Compare a shared sentence, release-to-first-audio time and mid-sentence interruption. Check the bundled voice offline and repeat with a downloaded pack.
- Microphone capture with WASAPI. Show recording status in the main window and on the overlay. Never record unless the key is held or toggled on.
- Speech-to-text per P3: first a spike with a go/no-go on the Windows speech recognition options (package identity, online-speech setting), reported before building on it. If no-go, use a cloud STT backend and/or a local OpenAI-compatible /v1/audio/transcriptions endpoint I already run. Transcription uses its own backend.
- A speech-to-text provider interface so backends are swappable. Report which options work offline.
- Text-to-speech with bundled Kokoro. It reads short answers and captions, with a stop key. The existing Mute setting must now work.
- Flow: hold the key, speak, the transcript goes in as a normal question, and the answer appears as a caption and is spoken. Don't assume the chat model accepts audio.
- Tests: the STT interface against a mock, and a recorded sample through whichever backend works.
```

Check by hand: hold the key and speak over different apps. Mute works. Try with an elevated window in front. Confirm the indicator is on only while recording.

### M5b: JetBrains editor-context plugin (deferred)

The scope below is saved for a future request. M9 can use pasted code and a user-selected screen region for its IDE profile.

```
Read PROJECT.md and STATUS.md. Milestone 5b: a minimal JetBrains IDE integration. First ask which JetBrains IDE and version I use (CLion, Rider, or PyCharm), and list the tools needed (JDK, Gradle) before installing anything.
- A plugin (Kotlin) that sends the current file path, selection, caret line, and compiler/inspection errors to the app over localhost only, with a random auth token. Verify the plugin API for my IDE version, and whether the IDE has a built-in server that would make a plugin unnecessary. Check whether one codebase can target several JetBrains IDEs.
- The app side: a context-layer interface that the guidance loop and chat can read, with a status indicator and nothing more.
- Show what context will be sent to a cloud model before it's sent, and allow excluding files or folders.
- Tests: the app side against a mock plugin message stream, including a bad token.
Done when a question about the file open in my IDE is answered using its real contents.
```

Check by hand: ask about the file open in your IDE and confirm the answer uses its real contents. Check the pre-send preview and the exclusion setting.

### M5c: User-requested desktop actions

After the M5a targeting checks pass, let the user ask Buddy to open an installed app or invoke one named control. The model proposes a supported action and the native host resolves its arguments. Show the target and action in the panel. Immediately before execution, recheck the window and control. A changed target, user cancellation or ambiguous match ends the step. Report the observed outcome. Keep a guide-only session free of desktop actions. Exercise Invoke on a Buddy-owned test window in automation and use owner-initiated sessions for real apps.

### M6: Visuals (effort: medium)

Give each prepared lesson a compact name and validated parameters. Measure the
generated tokens and whether the drawing still explains the concept. Rotate and
replay from saved geometry with zero additional model calls. Evaluate Three.js
OrbitControls in the panel if the native projection falls short for interactive
inspection. [Three.js OrbitControls](https://threejs.org/docs/#examples/en/controls/OrbitControls)

Exercise the whole path with an ordinary typed or spoken question. For a C++
pointer lesson, use the variable names and initial values from the user's snippet.
Keep the diagram through a follow-up reassignment and update the arrow and value
when each change is explained. Run the same question with local Gemma and a cloud
answer model, using the same narrator. Score target and value accuracy separately
from the wording and voice quality. For 3D, verify a visible rotation and distinguish
the moving local axes from the fixed world axes.

```
Read PROJECT.md and STATUS.md. Milestone 6: narrated drawings on screen and interactive examples in the panel.
- Once the pointer lesson works from a question, extend the same drawing path to a labelled 2D vector projection and a rotating 3D wireframe cube illustrating local and world axes. Project validated 3D geometry into the floating drawing canvas. Pair each drawing step with a caption and optional speech from the same lesson step. Put replay, pause, rotation and dismiss in the panel. Check that the underlying editor still receives input.
- Render model-generated SVG, Mermaid, KaTeX, and HTML/JS in a sandboxed iframe (sandbox="allow-scripts" without allow-same-origin) under a strict CSP with no network access. Vendor Mermaid and KaTeX locally at pinned versions, and tell me the size they add.
- Validate before display: parse SVG, catch runtime errors inside the iframe, and report them to the host so the caller can auto-retry once.
- Wire it to chat: a supported visual opens in the drawing canvas, and the short caption points to it. Theme tokens apply.
- Tests with valid and malformed samples, including scripts that try a network request, try to reach the parent page, and loop forever. The infinite loop must not freeze the chat UI. If an iframe can freeze it, move visuals to a separate WebView2 instance and report that. Make sure P7's blocking still allows the sandboxed iframe.
Done when the model can return a diagram and an interactive example, and bad ones are caught instead of shown.
```

Check by hand: ask for a diagram and an interactive example. Confirm a broken one is caught, and that a looping script doesn't freeze the chat.

### M7: Router (effort: high)

Benchmark the owner's local Gemma 4 12B instruction-tuned, four-bit setup as a
candidate. Record the actual model file, image support, memory use and warm
response time with Unreal open. Test a meaningful question about a known screen
region and score its answer. Reuse a stable prompt prefix where llama-server
supports caching. On identical requests compare cached prompt tokens, time to
first token, output tokens and answer quality. Report local processing time and
cloud billing separately. [llama-server documentation](https://github.com/ggml-org/llama.cpp/blob/master/tools/server/README.md)

```
Read PROJECT.md and STATUS.md. Milestone 7: the router.
- Before using real API keys on editable provider origins, bind credentials to the provider, scheme, host and effective port. Re-enter legacy keys if their original destination is uncertain. A loopback address describes the connection. Display known cloud execution and treat unknown forwarding as unknown. Recheck attachment consent on a different destination.
- Implement route(request, context) -> {tier, model, reason} as pure, unit-tested logic with the three stages in PROJECT.md: hard constraints (capability, privacy switch, endpoint reachable and model available, context length, user pins), rule-based difficulty prediction into tiers, and verification with escalation.
- Local tiers are user-assigned slots from the models the endpoint connector found. With one local model there is one slot, and with none the app is cloud-only. Tier-to-model mapping lives in settings.
- Verifiers: SVG/HTML parse check, JSON schema check, code syntax check, truncation/repetition check. Retry once, then escalate with the same context.
- Modes: Local first, Balanced, Best quality, Local only. A privacy switch that blocks screenshots from going to any non-loopback endpoint. A cloud spending cap with a warning before it's hit.
- UI: label each answer with its model and reason, plus a "Retry with a stronger model" button. Local-only decision logging.
- A golden test set of 40 prompts (easy, medium, hard, visual, code) with expected tier ranges, and a script that shows how routing changes when rules are edited.
Done when routing, escalation, and the privacy block work under test.
```

Check by hand: turn on the privacy switch and confirm no screenshot goes to cloud. Trigger an escalation with a hard visual request. Set a low spend cap and confirm the warning appears.

### M8: Polish and onboarding (effort: low)

Prototype the Glance-style edge workbench with the current lesson and replay,
a pinned note, and a reference file with a quick preview. Check pointer and
keyboard opening, pinning, dismissing and focus return while Unreal is open.
The existing near-cursor controls should still work with the workbench closed.

```
Read PROJECT.md and STATUS.md. Milestone 8: themes, onboarding, polish. The floating panel already exists from M1.5, so don't rebuild it.
- Load every JSON theme in the themes folder. Validate (token values only, no scripts or arbitrary CSS) and fall back to the default with a visible warning on bad files.
- Ship light, dark, high-contrast, and two more distinct themes, including overlay tokens.
- Theme settings page: pick a theme, import/export a theme file, and a simple editor with live preview and a text-contrast warning.
- First-run onboarding: pick a provider and key (or a local server), learn the hotkey, and see a plain-language privacy explanation of what is sent where.
- An option to start with Windows.
- Keyboard accessibility, and visible states for loading, streaming, and errors across the panel, captions, and main window.
Done when I can create my own theme file and see it applied everywhere, including the overlay, and a first run feels complete.
```

Check by hand: write your own theme file and load it, including a deliberately broken one. Run first-run onboarding on a fresh profile.

### M9: App profiles and tutor behavior (effort: medium)

```
Read PROJECT.md and STATUS.md. Milestone 9: app profiles and tutor behavior. Use pasted code and user-selected screen context for IDE questions.
- An app profile system: window-title and process matching, a per-app knowledge base file, and context layers in priority order (app integration, UIA, vision + OCR).
- Profiles for my main JetBrains IDE and Unreal Editor, with short knowledge bases of their menus, panels, and workflows. For Unreal, include how C++ UPROPERTY/UFUNCTION relate to Blueprints.
- The tutor system prompt from PROJECT.md. When I'm coding, prefer hints and ask me to try first, but give full code when I ask.
- Tests: profile matching, and three real guidance tasks end to end, reporting what failed.
```

Check by hand: try the three guidance tasks yourself and note where it points wrongly.

### M10: Installer and release (effort: medium)

```
Read PROJECT.md and STATUS.md. Milestone 10: packaging and release.
- Compare Inno Setup and WiX and recommend one before building. Build a Windows installer that checks for the WebView2 Runtime and the VC++ redistributable and installs them if missing. No models or inference runtimes are bundled. It includes the LICENSE and THIRD_PARTY_NOTICES.md.
- Clean uninstall, with an option to keep or remove settings, themes, and stored data.
- Release build settings, version stamping, and a log folder with rotation.
- A GitHub Releases process: the installer, a SHA-256 checksum file, and a release-notes template.
- Explain code signing and SmartScreen for an unsigned build, and what I'd need to sign it.
- A checklist for testing on a clean Windows machine with no dev tools, then run what you can.
Done when the installer works on a clean machine, or the remaining gaps are listed.
```

Check by hand: install and uninstall on a clean Windows machine or VM. Press F12 and right-click in the release build and confirm both do nothing.

## Later and utility prompts

### More app profiles (effort: medium)

```
Read PROJECT.md and STATUS.md. Add an app profile for [PyCharm / Unreal Editor / another app].
- First inspect what UIA exposes and report coverage. For PyCharm, use pasted code and user-selected screen context. For Unreal, verify what the installed engine version supports before using Python editor scripting or Remote Control.
- Write the knowledge base file for its menus, panels, and common workflows.
- Test three real guidance tasks end to end and report what failed.
```

### Resume after a failure or an out-of-quota error

```
Read PROJECT.md and STATUS.md. Resume milestone [X]. Don't redo finished work or repeat research. Fix these issues: [list]. Then update STATUS.md and stop.
```

### Public release cleanup (before the first push, or any time)

```
Read PROJECT.md and STATUS.md. Prepare the repo for a public open-source release (MIT license). Do not commit and do not push.
1. Secrets: scan the working tree and all git history for API keys, tokens, and credentials, including the spikes/, tests/, and scripts/ folders and any saved settings or logs. Report anything found.
2. Personal data: find machine-specific paths, usernames, and test profile folders in committed files (STATUS.md, docs, scripts, logs) and propose generic replacements. Apply them after showing me the list.
3. THIRD_PARTY_NOTICES.md: list every dependency (vcpkg.json packages, vendored front-end files, and spike code) with its license text or a link and its version, checked against the real package metadata. Flag any license that conflicts with MIT or needs special treatment, including the WebView2 SDK.
4. README.md: what Buddy is and its current status (honestly: which milestones are done and which are not), screenshots if easy, build steps from a clean machine, how to run it, and a short privacy note (what's sent where). Say it isn't affiliated with HeyClicky and that models and servers are the user's own.
5. .gitignore: make sure build output, user profile data, and anything with keys are excluded. Remove .idea/ if it isn't already ignored.
6. Report what you found and changed, then stop.
```

## Completed milestones (reference only)

M0 was the planning and environment audit. Its results live in STATUS.md, and its decisions (P1-P7 and later changes) are recorded there.

### M1: Skeleton, WebView2 UI, themes, cloud chat

The cloud backend built here was an OpenAI-compatible client pointed at Anthropic's compatibility endpoint. The native adapter is M2b.

```
Read PROJECT.md and STATUS.md. Milestone 1: app skeleton.
- A C++20 Win32 host (CMake + vcpkg manifest mode) that creates the main window and embeds WebView2. Handle resize, DPI changes, focus, and keyboard input across the host/web boundary, and report any problems you find.
- Bundle the web assets with the exe and serve them through virtual host mapping. Use a strict CSP: the UI itself makes no network requests. No CDNs: vendor every front-end dependency locally at a pinned version.
- A JS-to-C++ bridge over WebView2 web messages: a small versioned message protocol, validated on both sides, used for chat, settings, and streamed tokens.
- Front-end in plain HTML/CSS and TypeScript or JavaScript, with no framework unless you justify one. If a build step is needed, keep it to one command and tell me.
- Theme system: design tokens as CSS variables loaded from JSON theme files in a themes folder. Ship light and dark, switch at runtime, no hardcoded colors.
- A provider interface chat(messages, images, tools) with streaming, plus one cloud backend. The API key lives in Windows Credential Manager and is entered on a settings page. All network calls come from C++ only. Use the libraries approved as P6.
- Chat UI: input box, streamed reply with Markdown and code blocks, and the active model name shown. Sanitize all model output before it touches the DOM and assume it is hostile.
- Catch2 tests: the provider interface against a mock backend, message-protocol validation, and theme loading/validation.
Done when I can type a message, see a streamed reply, and switch themes.
```

### M1.5: Companion shell

```
Read PROJECT.md and STATUS.md (STATUS.md wins on conflicts). Milestone 1.5: companion shell. Goal: make Buddy feel like an overlay companion, not a chat window. Reuse the M1 web UI and provider layer. Add no new model features.
- Tray: an icon with a menu (Open Buddy, Settings, Mute, Quit). Enforce a single instance. Start hidden in the tray; the main window opens only from the tray or on first run. Closing the main window hides it, and Quit exits.
- A configurable global hotkey (choose a default unlikely to conflict) starts a voice recording. Report clearly when the hotkey is already taken.
- Floating panel: frameless and always on top, appearing near the mouse cursor on the monitor under it, clamped to the work area, correct at high DPI and on multiple monitors. It provides a drawing surface for lessons and freehand ink. Esc or click-away hides it (a setting), a pin option keeps it open, and it remembers its size.
- Focus: manually opening the canvas gives its controls keyboard focus. A lesson can reveal it without activating it. Hiding it returns focus to the window that was active before. Report what Windows' foreground rules allow and how you worked around them.
- Spike and report only: can a WebView2 panel have rounded corners and a transparent background, and can a small visual follow the mouse? Don't build the cursor buddy, since that's M4.
- Tests: window placement as a pure function (cursor + monitors + work areas + panel size -> rect), and hotkey conflict handling.
Done when I can ask for a supported drawing, see it on the canvas beside the cursor, and keep working in the original app.
```

### M3 voice interaction clarification

The existing `Alt+Shift+Space` binding is the voice push-to-talk shortcut. It must start and stop the voice session rather than toggle the panel. Spoken questions and replies appear in the main conversation. A supported lesson reveals the drawing canvas. The desktop overlay handles cursor indicators, captions and highlights for actual screen targets.

Implementation has started with the local loopback transcription backend, bounded WAV/WASAPI capture, voice settings, voice-state protocol, and a speech preview with mute/stop behavior. The current build uses Kokoro with a downloadable voice catalog. The native hotkey path now uses `GetAsyncKeyState` release polling; a quick tap is the toggle fallback (recording continues until the next press). Overlay captions and caption speech landed 2026-11-18 (STATUS.md "M3 captions"). Manual acceptance checks remain.
