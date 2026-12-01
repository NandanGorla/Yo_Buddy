# Buddy: native Windows AI screen companion (HeyClicky-style tutor)

## Goal
Build a native Windows mentor that sits beside the cursor. Someone learning Unreal should be able to select a Blueprint node, ask what it does, and hear an explanation while Buddy sketches over the editor. They can ask for a demonstration or do the next step themselves. HeyClicky’s narrated drawings and Hitodama’s region selection and desktop actions are product references. Buddy uses its own interaction design and assets. [HeyClicky changelog](https://www.heyclicky.com/changelog) · [Hitodama](https://hitodama.in/)

The core lesson should work with a user-run chat model and local narrator, with no Buddy subscription or cloud account required. Kokoro is the default, with Heart included and optional voice downloads. Users can select ElevenLabs streaming speech with their own key and voice independently of the chat model.

## Product shape (overlay-first)
Buddy lives in the Windows tray. The voice shortcut records a question. The main window holds typed questions, streamed answers, history and settings. The floating panel is a drawing canvas for illustrated lessons and freehand marks. Open it from the tray or let a supported lesson reveal it beside the cursor while the editor keeps keyboard focus. The click-through desktop overlay carries the cursor ring, short captions and highlights anchored to real controls.

## Target
- Windows PCs in general, not one machine. x64 only for v1 (Windows on ARM is out of scope).
- Windows 11 is the primary target. Windows 10 22H2 is best-effort if it costs little.
- Distribution: direct-download installer first. The Microsoft Store is not a v1 goal.
- Chat inference runs on the chosen server. Narration uses the local CPU. Overlay and capture must work across NVIDIA, AMD, and Intel GPUs.
- The developer has ONE test machine (a Windows 11 laptop with an NVIDIA GPU and 16GB RAM). Mark every path that can't be tested on it (other GPU vendors, other Windows versions) as UNTESTED in STATUS.md and never claim it works.
- Out of scope: games, exclusive-fullscreen apps, DRM-protected video.
- Primary apps to support with guidance: Unreal Editor, JetBrains Rider, PyCharm.

## About the owner
MSc games programming student, comfortable in C++. Explain at that level.

## Decisions already made (do not reopen without a concrete reason)
- The earlier Rust/Tauri scaffolding was deleted on purpose. The core is C++.
- **Chat models are user-managed.** Connect to existing local chat servers or cloud providers. Buddy bundles the CPU Kokoro narrator and Heart. Users can download additional English voice packs in Settings.
- Capabilities vary by server and model. Never assume vision, audio, tool use, or context length: detect or probe them (see Feature 2).
- The developer's own setup (a llama-server on PATH, Gemma 4 12B available) is one test target. Also test against at least one other server (Ollama or LM Studio) and a mock server.
- Do not build large dependencies from source through vcpkg.

## Architecture (proposed; challenge any part with concrete reasons and ask me before deviating)
- Host: C++20 Win32 application, CMake + vcpkg in manifest mode, MSVC v143 toolset.
- UI: two bundled WebView2 pages sharing a theme and bridge, one for chat and settings and one for the drawing canvas. Assets are bundled and served through virtual host mapping. JavaScript talks to C++ through WebView2 web messages. Reasons: one UI stack, themes are CSS variables, no Qt LGPL or size burden for wide distribution, and the visuals need a web view anyway.
- **All model and network calls are made by the C++ host, never by JavaScript in the web UI.** This avoids CORS problems with local servers and keeps the UI sandboxed. The web UI itself makes no network requests.
- Screen overlay: a separate Win32 + Direct2D layered window. Topmost, click-through, non-activating, tool window. Call `SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE)` so it never appears in the app's own screenshots. Re-assert topmost when the foreground window changes. Correct on high DPI and multiple monitors.
- Capture: Windows Graphics Capture, with screenshots downscaled before sending to any model. Microphone: WASAPI. Hotkeys: RegisterHotKey. Element detection: UI Automation plus OCR (try Windows.Media.Ocr first).
- Visuals: model-generated SVG, Mermaid, KaTeX, and HTML/JS render in a sandboxed iframe (`sandbox="allow-scripts"` without `allow-same-origin`) under a strict CSP with no network access.
- Threads: the UI thread never blocks. Model calls, capture, and OCR run on workers, and tokens stream to the UI.
- Installer: small. App plus a check for the WebView2 Runtime and the VC++ redistributable, installing them if missing.

## Features
1. **Provider abstraction:** one interface `chat(messages, images, tools)` with streaming. Backends: local endpoints (any OpenAI-compatible URL) and cloud APIs (Anthropic, OpenAI, Google). API keys go in Windows Credential Manager, never in plain config files.
2. **Local endpoint connector:** probe common default ports on loopback and also accept a manual URL (verify the current defaults in each server's docs; as far as I know Ollama is 11434, LM Studio 1234, llama-server 8080). List available models through `/v1/models` and any richer server-specific API. Detect capabilities (vision, tools, context length) from the server where it reports them. Otherwise let the user set them, or offer a "Test model" button that sends a tiny test image. Handle: server not running (clear message and a link to install Ollama or LM Studio, but never download anything for them), slow first request while a model loads (show a loading state, long timeout), model unloaded mid-session, and context-overflow errors. "Local" means loopback only (127.0.0.1, ::1, localhost). Any other host counts as remote for the privacy rules and shows a warning.
3. **Voice:** push-to-talk hotkey. A speech-to-text provider interface: v1 uses Windows built-in speech recognition and/or a cloud STT, and may use a local OpenAI-compatible `/v1/audio/transcriptions` endpoint if the user runs one. Kokoro handles spoken output locally. Do not assume the chat model accepts audio input.
4. **Router:** three stages. (a) Hard constraints, never learned: required capability, privacy switch, endpoint reachable and model available, context length, user pins. (b) Rule-based difficulty prediction into tiers (local small, local large, cloud fast, cloud strong). Local tiers are slots the user assigns from the models they already have; with one local model there is one slot, and with none the app is cloud-only. (c) Verification and escalation: SVG/HTML parses, JSON matches schema, code passes a syntax check, output not truncated or repetitive. Retry once, then escalate with the same context. Modes: Local first, Balanced, Best quality, Local only. Add a cloud spending cap, a label on every answer showing the model and reason, and a "Retry with a stronger model" button. Log decisions locally only. `route(request, context) -> {tier, model, reason}` is pure, unit-tested logic.
5. **On-screen drawing:** the model returns structured commands (arrow, circle, highlight, label, pulse), for example `{"type":"arrow","target":{"element_id":7},"label":"click here"}`. The model picks numbered element IDs detected by UIA and OCR instead of guessing pixels. Validate strictly and reject malformed commands without crashing.
6. **Step-by-step guidance loop:** goal, observe (screenshot + UIA tree + OCR), plan ONE step, show it (highlight + short caption or voice), detect completion (UIA events, screenshot diff, or a "next" hotkey), repeat. Each step has `element_id`, `instruction`, `highlight`, `expect`, and `why`. Re-plan if the screen changes unexpectedly. Guide-only by default, with no automatic clicking.
7. **Visuals:** diagrams, plots, algorithm animations, and interactive examples. Validate before showing, and auto-retry once on failure.
8. **App profiles:** Match the app by window title and use a short knowledge base. Prefer an available app integration, followed by UI Automation, then vision and OCR. Inspect what UI Automation exposes in each app. Start with Rider using pasted code and user-selected screen context. Direct JetBrains editor context is deferred under M5b. Unreal integration options include Python and Remote Control.
9. **Themes:** design tokens only (bg, surface, text, accent, border, radius, fonts, plus separate overlay tokens) as CSS variables. Themes are JSON files in a themes folder. Ship light, dark, and high-contrast. Users can add their own. Validate theme files, accept token values only (no scripts or arbitrary CSS), and fall back to the default on error.
10. **Privacy:** default to the selected window. Show the exact image and destination before sharing. Scope approval to the question being composed. Apply exclusions before capture and explain the wider scope when someone selects an entire monitor. Sensitive-field exclusion is best effort (D15). Keep telemetry off.

## Mentor experience to build

- **Ask about this area.** Let the user mark a region within their selected window, by pointer or keyboard, and preview that crop. Keep the screen position of the crop so an answer can point back to the same place. Each press of Next can request one fresh observation.
- **Draw while explaining.** Reveal one visual change with each spoken or captioned step. Start by moving an arrow when a pasted C++ snippet reassigns a pointer. For geometry lessons, show two arrows for a vector projection and rotate a wireframe cube to explain local and world axes. Use validated geometry and camera parameters. Project the vertices into the floating canvas for the first 3D lesson. Keep the overlay click-through and put pause, replay and rotation controls in the panel. [DirectXMath projection](https://learn.microsoft.com/en-us/windows/win32/api/directxmath/nf-directxmath-xmvector3project)
- **Do a step for me.** Guidance remains the default. On an explicit request to act, show the intended action and target. Start with opening a known app and invoking a named button in the chosen window. The native host checks the target again, performs the supported action once, and observes the result before continuing. An ambiguous target returns control to the user. [Windows UI Automation Invoke pattern](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-implementinginvoke)
- **Speak naturally and yield immediately.** Identify the Kokoro voice that played. Let the user hear the same short lesson with each available voice. Give opening the panel and recording speech distinct controls. Keep hold-to-talk and toggle as explicit voice modes. Time the interval from releasing the key to the first audible word, and from interrupting to silence.
- **Keep the lesson within reach.** The ring marks what Buddy is explaining over the editor. A workbench at the screen edge holds the current lesson, its replay controls, and the user's pinned notes and reference files. Let the user open it with the pointer or keyboard, pin it while working, and dismiss it back to the editor. Glance's edge workbench and file previews are the interaction reference. [Glance workbench](https://glancepc.com/en/)

The local mentor baseline is the owner's Gemma 4 12B chat server with the bundled CPU
Kokoro narrator. Evaluate Handy for optional dictation into the
focused composer. Keep transcripts editable when using external dictation. For common
lessons, let the model choose a prepared drawing and supply its labels and dimensions.
The host can animate, rotate and replay that drawing locally. M3, M6 and M7 in
[MILESTONES.md](MILESTONES.md) define the experiments and acceptance criteria.

## Tutor behavior (system prompt for the in-app model)

Friendly, casual, approachable, and adaptive. Lead with direct, clear answers, provide practical examples, and offer full code when helpful or asked. Adapt naturally to the user's technical background without being patronizing or overly academic. Keep answers conversational and concise. Say so when unsure instead of guessing.

## Build order
- M0: Plan, environment audit, and verification (no application code).
- M1: App skeleton: Win32 host + WebView2 UI, theme tokens, provider interface, one cloud backend.
- M2: Local endpoint connector: discovery, model list, capability detection, streaming, and error/cold-start handling.
- M3: Voice: push-to-talk, STT provider interface, bundled Kokoro narrator.
- M4: Overlay window, screen capture with self-exclusion, drawing commands.
- M5a: Locate controls and guide one step at a time. M5b (JetBrains editor-context plugin) is deferred. M5c adds user-requested desktop actions after targeting checks pass.
- M6: Narrated 2D and 3D overlay lessons and a sandboxed visuals panel.
- M7: Router with tiers, verification, escalation, and local logging.
- M8: Theme UI and polish.
- M9: App profiles and tutor behavior for Rider and Unreal.
- M10: Installer and packaging.

## Working rules
- Do one milestone at a time. Each must build and run before moving on.
- Before using a library or API, check its current docs and version. Don't rely on memory for versions, ports, or function names.
- Write unit tests for the router, endpoint connector (against a mock server), and theme validation.
- Tell me plainly what you tested, what you couldn't test, and what's still guesswork. Don't claim something works unless you ran it.
- Ask me before making a large architectural change.
- Keep STATUS.md current: milestone checklist, decisions, known issues, and an UNTESTED list.
