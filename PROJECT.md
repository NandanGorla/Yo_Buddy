# Buddy project brief

Buddy is a voice-first Windows mentor. A student working in Unreal Editor should be able to mark a Blueprint node, ask what it does, hear an explanation and see a drawing without losing keyboard focus. The same lesson should work with a user-run chat server and local narration, without a cloud account or Buddy subscription.

[How to run Buddy](README.md#run) · [Current decisions](STATUS.md#decisions) · [Release sequence and scope](docs/planning/RELEASE_ROADMAP.md) · [Acceptance checklist](TESTING.md)

## Product behavior

- **Voice** is the primary input. The shortcut records a question. Opening the drawing canvas is a separate action. Interrupt playback when a new recording starts. If the model is still processing, queue the next spoken question.
- **Main window** holds typed questions, replies, history and settings. Chat is optional. Spoken explanations and drawings should make sense without it.
- **Floating canvas** shows the lesson and accepts freehand ink. A user can pause, step, replay and rotate a drawing. A question about a selected object refers to the displayed pose. Let the editor keep focus when an illustrated answer reveals the panel.
- **Desktop overlay** shows the cursor ring, short status captions and cues anchored to real controls. Keep it click-through. When a target changes, clear the cue and let the user retry. Never raise another application to salvage a stale target.
- **Guidance** leaves the user in control. A future request to act requires a separate preview, approval, target check and observed result. The first target apps are Unreal Editor, Rider and PyCharm.
- **Privacy** starts with a selected window. Show the exact image, model and endpoint before sharing. Explain the wider scope of a monitor. Bind approval to one draft and destination. Keep telemetry off. See [data flows](README.md#privacy) and [D15](STATUS.md#decisions).

## Architecture

| Area | Design |
| --- | --- |
| Native host | C++20, Win32 and CMake. Keep the UI thread responsive. Run model requests, capture and OCR on workers and discard stale results. [Toolchain and platform decisions](STATUS.md#decisions) |
| UI | Two WebView2 pages use bundled assets on a virtual host. Validate versioned messages on both sides. Only the native host can reach the network. Load shared theme tokens from validated JSON. Reject scripts and arbitrary CSS and fall back to a default theme. |
| Overlay and capture | Direct2D on a topmost, non-activating layered tool window. Recheck stacking on foreground changes. Use Windows Graphics Capture, downscale on the host and verify exclusion on real frames. Target NVIDIA, AMD and Intel hardware. |
| Teaching | Validate bounded shape, path, label and mesh commands before rendering. The host projects wireframes, retains step context and pairs each step with its caption and narration. The integer pointer walkthrough is one deterministic example. Interactive content has a separate [M6.4 boundary](docs/planning/RELEASE_ROADMAP.md#m6-and-m91-lesson-checks). |
| Providers | One streaming interface for messages, images and supported tools. Probe capabilities and allow manual endpoint and model selection. Treat only loopback as a local connection. Keep keys in Windows Credential Manager scoped to provider and canonical origin. |
| Audio | WASAPI recording and a separate speech-to-text backend. Chat models need no audio support. Kokoro with Heart supplies the offline default. Users can opt in to extra voices or ElevenLabs independently of chat. |
| Grounding | Use UI Automation when available. For future approved image paths, evaluate OCR and vision for text, icons and graphs. The model selects an observed ID. The host verifies and positions the cue. |

The initial distribution targets ordinary desktop apps. Games, exclusive fullscreen, DRM-protected video, Windows on ARM and Microsoft Store distribution are outside v1. See the [product references](docs/planning/PRODUCT_REFERENCES.md), [Clicky source comparison](docs/planning/CLICKY_COMPARISON.md) and [technology evaluation](docs/planning/TECHNOLOGY_EVALUATION.md) for evidence behind the design.

## Tutor behavior

Friendly, casual, approachable, and adaptive. Lead with direct, clear answers, provide practical examples, and offer full code when helpful or asked. Adapt naturally to the user's technical background without being patronizing or overly academic. Keep answers conversational and concise. Say so when unsure instead of guessing.

The owner is an MSc games programming student comfortable with C++. For coding lessons, offer a hint and a chance to try first. Give full code when requested.

## Working rules

1. Read [current status](STATUS.md), the [milestone directory](docs/planning/RELEASE_ROADMAP.md#milestone-directory), the relevant brief and [tests](TESTING.md). Check the current diff and preserve existing work. Work within the assigned milestone. Keep historical IDs when splitting a task.
2. Check current primary documentation and versions before choosing APIs or dependencies. Prefer the smallest change that meets the brief. Alternative languages and frameworks can be evaluated. Get approval for major architectural changes, migrations, paid calls, new privileged access and large installs.
3. For scoped local coding work, give the owner's Gemma worker relevant source excerpts and current API details. Review the result locally. Stop repeated attempts after one focused retry.
4. Treat model output as untrusted. Validate it before it reaches the DOM or overlay. Keep credentials, screenshots and private content out of diagnostics. Make cancellation and unavailable capabilities explicit. Automated input is limited to Buddy-owned windows. Leave other applications and system settings alone.
5. Cover failures and regressions with unit tests and integration fixtures. Include mock endpoints, theme validation and pure routing tests where relevant. Build and run the affected Debug and Release suites. Report actual counts, workload, configuration, baseline, failures and untested paths. Record exact steps and expected results for hardware or account checks.
6. Isolate changes behind the relevant adapter or feature setting. On failure, stop workers and subscriptions and restore the previous path. Migrate data transactionally with a tested, restorable copy where needed.
7. Update [status and evidence](STATUS.md) and [reproduction steps](TESTING.md). Change the roadmap for scope or dependency changes and the README for delivered behavior. Check licenses before reuse and record new dependencies and vendored material in [third-party notices](THIRD_PARTY_NOTICES.md).
8. Report the result and remaining checks, then stop at the assigned boundary. Leave acceptance, commits, tags, pushes and distribution to the owner. Do not reset the working tree or send material externally without authorization.
