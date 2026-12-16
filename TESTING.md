# Buddy testing checklist

Choose the [milestone](docs/planning/RELEASE_ROADMAP.md#milestone-directory) under test. Check items only on the target build. Record the date, build, Windows version, hardware and results in [STATUS.md](STATUS.md). Link detailed results under [verification](docs/verification/). Keep simulated, physical and paid checks separate.

[Capture](#capture-isolation-and-region-checks) · [Pointing](#single-step-cursor-pointing) · [Voice](#m3--voice) · [Drawing accuracy](#m21-live-local-drawing-gate) · [Release](#final-sign-off)

## Before testing

- [ ] Build clean Debug and Release configurations from a clean checkout.
- [ ] Run the complete automated suite in both configurations.
- [ ] Confirm the test count and zero failures in the build output.
- [ ] Run a secret scan and confirm no credentials, tokens, or private data are
      present in source, logs, screenshots, or packaged artifacts.
- [ ] Start with a fresh `BUDDY_PROFILE` or clean `%LOCALAPPDATA%\Buddy` data
      directory where the test requires first-run behavior.
- [ ] Confirm test providers, model identifiers, endpoints, and keys are
      dedicated low-limit test resources.

## M1 and M1.5 — application and companion shell

- [ ] First run opens the main window; later runs start hidden in the tray.
- [ ] A second instance focuses the existing instance and exits.
- [ ] Tray Open, Settings, Mute, and Quit actions work.
- [ ] The configured global hotkey works as a real key press over another app.
- [ ] The panel appears beside the cursor, stays within the work area, and
      does not steal focus incorrectly.
- [ ] Esc, Hide, click-away and pinning behave correctly. The voice shortcut starts recording with the canvas closed.
- [ ] Focus returns to the previous application after hiding.
- [ ] Header dragging and edge resizing work with real mouse input.
- [ ] Size, theme, hotkey, mute, and panel settings persist across restart.
- [ ] Streamed conversation appears in the main window. Both windows follow theme and lesson changes.
- [ ] Minimum size, DPI changes, multiple monitors, mixed DPI, and monitor
      edges work.
- [ ] WebView2 navigation, CSP, Trusted Types, hostile Markdown, links,
      popups, clipboard-read, microphone, and geolocation restrictions hold.
- [ ] Closing the window hides it; tray Quit exits without orphaned WebView2
      processes.

## M2 and M2b — providers

- [ ] Save a dummy key for one origin, change the host or port, and verify the
      new mock endpoint never receives the old key. Cover an upgraded profile.
- [ ] A loopback server configured to forward inference to the cloud is labelled
      accurately when the backend reports this. An unknown backend shows the
      connection destination without promising offline processing.

- [ ] OpenAI-compatible provider streams a real reply and supports Stop.
- [ ] Native Anthropic provider streams a real reply and supports Stop.
- [ ] Local server accepts a loopback URL and a manually entered model.
- [ ] Non-loopback Local URLs are rejected or treated as remote according to
      the privacy rules.
- [ ] Local streaming works with the selected server and model.
- [ ] Local model vision test reports success and failure clearly.
- [ ] Test server not running, slow model load, model unload, context overflow,
      empty reply, dropped stream, malformed stream, and timeout are clear and
      non-blocking.
- [ ] Invalid key, rate limit, overload, malformed error, and server error
      responses produce useful messages without leaking the key.
- [ ] Anthropic image input, tools, usage, system prompt, and conversation
      history work against the real service.
- [ ] Provider model configuration is editable and no stale hardcoded model
      list is required.
- [ ] API keys are stored only in Credential Manager and never appear in
      settings files, UI state, logs, unauthorized requests or crash output.
- [ ] HTTP is accepted only for loopback; HTTPS certificate validation and
      redirect refusal work for remote providers.

### M2.1 live local drawing gate

Use a fresh muted Debug profile, a local endpoint and a 520 × 400 panel. Start a new chat for each of the [five fixed questions](tests/fixtures/general-drawing.json). Keep the original wording. Include the [held-out lists](docs/verification/m2.1/c02-2026-12-06/results.json) and compare with the [15 December evidence](docs/verification/m2.1/2026-12-15/report.md).

- [ ] **Search** — Check that the focus arrow and both bracket endpoints align with the cells. The labels read “Midpoint” and “Remaining”. The bracket covers 10, 12 and 14 and excludes the focus. Search for 5 in [1, 3, 5, 7, 9, 11, 13] to reverse the direction. The arrow points to 7 and only 1, 3 and 5 remain.
- [ ] **Weekdays** — Ask “Draw Monday through Sunday in order and highlight Thursday through Sunday.” Include all of Sunday and none of Wednesday. Check labels for overlap.
- [ ] **Other drawings** — Check the complete directed water cycle, both connected triangles and edge counts after turning the prism, the clock numerals and both hands at the center, and one X inside both Venn circles. Score the geometry independently of the explanation.
- [ ] **Recovery** — Follow with a text-only question and check that the lesson clears. Stop a new drawing before it finishes. Expect no repair or partial scene.
- [ ] **Evidence** — Record endpoint type, exact model, build, calls, first visible geometry time, screenshot and result for each attempt. Retain initial failures. Separate model repairs from manual retests.

From the repository root, run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\docs\verification\m2.1\run_geometry_suite.ps1` to check the nine recorded pass and rejection expectations offline. The native `[drawing]` suite also replays the [saved local model attempts](docs/verification/m2.1/integration-2026-12-05.json) through the application parser, including both repairs.

Run `buddy_tests "[drawing]"` for streaming, layout, 3D projection, follow-ups, text-only requests, cancellation, rejected schemas, unavailable backends, malformed output, invalid indices and stale lessons.

## M3 — voice

Run `buddy_tests "[.kokoro-network]"` for a real Bella download and offline replay from a fresh test profile. `buddy_tests "[.speech-device]"` exercises playback and mute on a Windows audio device.

Run `buddy_tests "[elevenlabs]"` for the cloud request, credential and voice-picker tests.
`buddy_tests "[.eleven-device]"` uses a simulated audio stream and the real Windows
audio device to check first playback before the download ends, cancellation and cached lesson replay.

- [ ] With your ElevenLabs key, load the account voices, select one, preview it, and
      compare the same sentence with Heart. Check a Gemma reply, a two-step lesson and
      mid-sentence mute. Record ElevenLabs' playback-start time and whether the captions
      feel aligned. Switch back to Kokoro and repeat the preview offline.

- [ ] Compare bundled Heart and downloaded Kokoro voices using identical text,
      speed and playback volume. Use one short code explanation and a minute-long
      lesson. Record which voice the owner would listen to for a whole lesson,
      whether pauses land before a new idea, and how the voice pronounces pointers,
      C++ and Unreal terms. Keep code in the caption and use spoken equivalents
      such as “the address of x” in narration. Record the engine that actually played.
- [ ] With Gemma and the narrator running locally, disconnect the internet and
      complete a pasted-code lesson once the models are loaded. Record first-audio
      delay with Unreal open, then interrupt midway and check for leftover narration.
- [ ] From a fresh profile, preview Heart offline. Download Emma, preview it and
      use it in a chat reply. Restart offline and verify Emma is still selected.
      Interrupt a different download and retry. Check that a failed download
      keeps the previous narrator and that the pack never appears half-installed.

- [ ] Preserve the shortcut on upgrade. Verify that opening the canvas never starts the mic. Hold to record, release to stop and test the quick-tap fallback. For explicit hold or toggle modes, check that an ambiguous release never latches hold mode and a second press stops toggle mode. Repeat with an elevated app in front.
- [ ] Pressing the shortcut during a transcription does nothing and the UI stays responsive.
- [ ] Cancel voice (tray and UI) drops a recording, abandons a transcription and stops speech.
- [ ] Quitting while recording sends nothing to the transcription server.
- [ ] Start recording during playback and check that the previous speech stops. Speak while a model answer is pending. The new question waits, the earlier answer finishes in chat and stale audio stays silent. Exercise rapid restarts, cancellation, provider changes and late callbacks. Test missing credentials and missing models separately.
- [ ] Recording status appears in the main window and the listening ring appears on the desktop.
- [ ] WASAPI capture handles device changes, no device, silence, and cancel.
- [ ] STT works through the selected backend and reports offline/online
      behavior accurately.
- [ ] STT errors, malformed responses, cancellation, and timeouts are clear.
- [ ] Bundled Kokoro reads short answers and captions and can be stopped.
- [ ] Mute suppresses speech (also mid-sentence) and persists across restart.
- [ ] Changing the Kokoro voice and speaking rate audibly changes the next reply.
- [ ] Reuse “Rotate the cube. Its local X axis moves with it” across previews.
      Record technical-word pronunciation and the voice shown in Last playback.
      Confirm synthesis makes zero network requests after installation.
- [ ] For M3.1 measure cold and warm release-to-first-audio and interruption-to-silence over 20 trials. Keep Heart's rate fixed and time chat generation separately. Check the prepared second step after pause, mute and a voice change. Interrupt during a drawing and between sentences. Listen for repeated words, skipped text or leftover audio.
- [ ] A recorded sample completes the voice flow: speak, transcript, answer,
      caption, and spoken response.

### Managed local Whisper

On a clean debug profile, try push-to-talk before a speech server is configured. Decline setup and confirm no microphone starts. Use the tray menu to retry. With the approved helper installed, restart the profile and verify Buddy owns a Whisper process listening only on IPv4 loopback. Send a synthetic multipart WAV to its speech route, verify the expected transcript, and confirm Buddy Quit removes the exact helper. Test real microphone/hotkey separately. Save an external loopback URL in Settings and confirm this disables the managed helper without changing narration or chat.

### Optional dictation comparison

For M3.2 compare Handy and Buddy with the composer focused and shortcuts distinct. Dictate the same Unreal questions, including `UPROPERTY`, `FVector` and Niagara. Try custom words and record corrections, time to editable text and accidental sends.

### OpenWhisper speech-engine comparison

Only documentation has been reviewed. See [Knuckles92/OpenWhisper](https://github.com/Knuckles92/OpenWhisper), [Windows speech engines and model options](https://openwhisper.fiorilabs.tech/docs/choosing-a-model/).

Compare local Parakeet Unified EN 0.6B through transcribe.cpp with Buddy's current local Whisper Base. Use CPU first, with an optional Vulkan measurement on the same Windows machine and no concurrent switch of microphone or capture settings. Do not treat OpenWhisper vendor timings as Buddy results. Check runtime and weights licenses before copying or distributing anything. Do not install the whole app as a Buddy dependency or enable auto-paste, AI cleanup, saved recordings or remote sharing for this comparison.

1. Compare both engines on the same local audio fixtures, with similarity judged against the intended command and target. Include "Where is Obsidian?", "Point me to Obsidian", "Where is the new chat?", "Point to clock on screen", a missing target, additional app names that were not used for tuning, and quiet/no-speech clips. Use existing synthetic fixtures first. Collect a physical-microphone sample only with explicit participation and keep it local.
2. Record the raw transcript, command intent and exact target accuracy. Count false commands for silence and failures to acknowledge a completed recording. Measure time to first feedback, key release to final transcript, and key release to visible result. Report warm and cold startup separately.
3. Feed both transcripts into the same Buddy dispatch on the same visible fixtures. Compare transcription errors independently of the pointing model. For end-to-end guidance, verify receipt of the full transcript, a grounded direction or clarification, and preservation of physical mouse position and keyboard focus. Record model calls and latency.

## M4 — overlay, capture, and drawing

### Capture isolation and region checks

The [16 December reference review](docs/planning/CLICKY_COMPARISON.md#capture-and-pointing) identified a gap between rejecting a Buddy window as a target and excluding all Buddy surfaces from an entire monitor image. Use a dedicated test desktop with synthetic content and a loopback mock for monitor tests. Record the build, OS, origin, scale, frame size and timing. Keep the source image local.

- [ ] **Window control.** Capture a fixture with two colored targets under the overlay. Check its known pixels before and after downscaling, PNG decoding and display. Verify the foreground window and physical cursor stay unchanged.
- [ ] **Monitor isolation.** Show distinct markers in Buddy's main window, panel, caption and overlay above a patterned fixture. Verify the markers are visible before capture. Compare the actual preview and decoded outbound image with the expected fixture. Require zero Buddy marker pixels and the expected underlying targets. Repeat after hiding and reopening the panel. Record behavior when exclusion fails, a protected window is present or another window on the monitor is excluded.
- [ ] **Consent.** Discard the preview, remove an attachment, duplicate a send, change the endpoint or policy during capture, reload and clear chat. Check zero image bytes for invalidated requests. For a valid send compare the decoded payload with the approved PNG and check exactly one image use. A separate voice turn must leave the typed attachment untouched.
- [ ] **Display changes.** Repeat the placement check at 100% and 150% with monitors left of and above the primary. Change scale, disconnect a display and move the window while a reply is pending. Require a fresh selection for changed geometry. No stale cue or forced focus switch is acceptable.
- [ ] **M5a.1 when available.** Select each neighboring target in both drag directions. Check only the chosen area reaches the mock. Verify the [negative-origin example](docs/planning/CLICKY_COMPARISON.md#capture-and-pointing), along with one deliberately invalid display ID. A confirmed spoken question must use its own selection. Escape must send zero pixels.

### Overlay and capture controls

- [ ] Select Show Buddy, move to each edge and finish or cancel a voice session.
      The ring stays visible. Draw demo shows an arrow, a rectangle and a pulsing
      circle on the drawing canvas. Clear removes all three and the manual ring.
      Compare the result with a Buddy capture using the isolation checks above.
- [ ] Run the desktop regression separately with `buddy_tests "[.overlay-window]"`.
      It reads the ring and outline pixels from Buddy's own layered window.
- [ ] On first opening the capture picker, Window is selected. Exercise Entire
      screen with two harmless test windows side by side and review the difference.
- [ ] Cancel a deliberately delayed capture and immediately start another.
      Only the second preview appears and the main window stays responsive.
- [ ] The Direct2D overlay is topmost, click-through and non-activating. Check tool-window behavior, `WDA_EXCLUDEFROMCAPTURE`, placement across displays, saved colors and CPU use while idle, following and animating.
- [ ] Arrow, circle, highlight, label, and pulse commands render correctly.
- [ ] Malformed, out-of-range, excessive, and hostile drawing commands are
      rejected safely.
- [ ] Verify explicit capture only, window and monitor downscaling, default password-manager exclusions, editable exclusions and the provider and endpoint in the preview. The image stays local until approval.
- [ ] When enabled, short typed answers show desktop captions. Ordinary replies keep the canvas closed. A supported example opens it with a drawing.
- [ ] Caption length, auto-fade and the short-reply caption setting work.
- [ ] Debug drawing and caption controls work.
- [ ] Test over fullscreen video and confirm no flicker, z-order issue, or
      focus stealing.

## M5a — grounding and guidance

- [ ] Use a known-text image in Buddy's intended install. Record OCR availability,
      recognized text and bounds, plus the visible fallback when OCR is unavailable.
- [ ] Compare an offset window, a downscaled crop and a negative monitor origin.
      Move the target before displaying a delayed reply. Unknown or stale element
      IDs produce no arrow. Record discovery, selection and placement separately.

- [ ] UI Automation grounding returns useful elements where available.
- [ ] OCR returns text boxes with correct screen bounds.
- [ ] Vision grounding handles non-text controls and diagrams.
- [ ] Screenshot annotations use stable numbered element IDs.
- [ ] Guidance validates `element_id`, `instruction`, `highlight`, `expect`,
      and `why` before displaying a step.
- [ ] The loop observes, plans one step, displays it, detects completion, and
      replans after unexpected screen changes.
- [ ] Guidance completes a real task in at least two supported applications.
- [ ] Measure 20–30 tasks across Rider/CLion, PyCharm, Unreal Editor, Notepad,
      and Windows Settings. Record hit rates by layer and application.
- [ ] Record the acceptance threshold and document where vision-only pointing
      is weak.
- [ ] Confirm exclusion lists and send preview apply to every captured frame.
- [ ] Confirm the product does not claim that password fields are never
      captured.

### Single-step cursor pointing

**Current owner check for AI-directed pointing.** With Obsidian visible on the taskbar, submit “Where, where is Obsidian?” and then “I'd like to get back to my notes in Obsidian.” Check that local Gemma receives each entire utterance, selects the verified app control and gives at most one short direction. Then try the normal hotkey and physical microphone. Record the transcript, chosen control, model calls, latency and actual ring position. If Obsidian has no visible icon, check whether Gemma can give one grounded next step, such as pointing at a visible Start or Search control. The user performs the step. Keep keyboard focus and the physical mouse in place. A guessed target, a general chat essay or an illustrated lesson fails this check.

With Buddy chat closed and Windows Settings (or a test window) in front, hold the global voice shortcut, say “Point at Display,” and release. Verify the existing companion moves to the named control without Buddy opening chat, taking focus, clicking, or moving the mouse. Repeat and switch to another app while holding the shortcut or transcribing: check that Buddy does not point into either app. A foreground desktop fixture with a simulated model reply also runs on request: `buddy_tests.exe "[.pointing-desktop]"`.

The desktop fixture also changes a permitted test-window title to an excluded title during focus handoff. The local model must receive zero requests.

Use a trusted loopback model and a synthetic window with two named buttons. Focus the fixture before opening Buddy. Send `/point Display` and check that the existing ring moves to Display, not the floating canvas. Confirm the target app keeps focus during pointing and the physical mouse is not moved. After eight seconds, the ring should return to following if already enabled, or disappear otherwise. Ask for a missing control and check that the ring does not move to another control. Switching away or moving the target window should cancel the marker. With a mock cloud configuration, verify that an absent key or excluded target produces zero requests. For an eligible target check that only the selected destination receives the goal and permitted control metadata.

With `BUDDY_TASKBAR_TEST_TARGET` set to the label of a visible taskbar app, the opt-in taskbar fixture checks that the rendered ring is at the icon, including when the taskbar lies outside the monitor work area.

- [ ] Compare “Where is Paris?” with an indirect request for a visible control. The intent check receives text only. Ordinary chat must skip control discovery. Exercise typed and spoken requests, cancellation, provider or policy changes, obscured targets, duplicate labels and mirrored taskbars.

### Local target hints

- Spoken commands use exact visible control names first. For an otherwise unmatched command, a single close visible button or taskbar label can show a short repeat cue. No marker is shown, no provider is asked to guess, and the spoken repeat prompt does not contain a screen label.
- Run the opt-in `[.pointing-desktop]` test on an unobstructed interactive Windows desktop, then repeat physically with the normal voice shortcut and the taskbar visible. Test exact "Obsidian", a close misrecognition such as "Obsidain", a genuinely absent name, and two similarly named visible buttons. For the latter three, the mouse, focus and ring must not move to a candidate.
- Include Moonshine first, Whisper Base as the current baseline, and Parakeet as a secondary comparison. Score the raw transcript and the final action separately, then compare the same clips with and without hints. Do not count a request to repeat as correct speech recognition.

## M5b — deferred JetBrains editor-context plugin checks

- [ ] Plugin builds with the documented JDK, Gradle, and Rider version.
- [ ] Plugin sends only the current file path, selection, caret line, and
      compiler/inspection errors.
- [ ] App accepts valid localhost messages with the random auth token.
- [ ] Bad token, malformed JSON, oversized context, disconnect, and stale
      context are rejected safely.
- [ ] A Rider question is answered using the actual open file context.
- [ ] Context preview shows exactly what will be sent to a cloud model.
- [ ] File/folder exclusions work and persist.

## M5c — desktop actions

- [ ] Ask for an explanation and confirm Buddy only guides. Then request one
      action on a named control in a Buddy-owned test window and verify its effect.
- [ ] Change the target or cancel after preview. Verify zero invocations. Repeat
      a completion callback and verify that a successful action happened once.

## M6 — mentor drawings and visuals sandbox

Use the [illustrated examples](README.md#try-an-illustrated-explanation) and additional live questions. Compare the same pointer walkthrough with local Gemma and an authorized cloud model using the same narrator. Score targets and values separately from voice quality. The [early muted baseline](docs/verification/HISTORY.md#pointer-baseline-2-december-2026) includes a second snippet and two geometry prompts.

- Ask for a right triangle with legs 5 and 12, then ask to double both legs. Check the proportions and labels 5, 12, 13 and then 10, 24, 26.
- Ask how a queue connects an input event to an event handler. Check the labels, direction of the arrows and whether the caption describes that drawing.
- Ask for a tetrahedron with local axes. Rotate it using the canvas buttons and check that the outline and axes move together. Replay and rotation should use no extra model requests.

Run `buddy_tests "[lesson]"` for parsing and chat control checks.
On Windows, `buddy_tests "[.lesson-display]"` checks the changing arrow and
value on the native overlay test fixture. `buddy_tests "[.lesson-desktop]"` sends a chat
question with a scripted model response and waits for two real Kokoro
utterances and their corresponding drawing steps.

- [ ] Ask Buddy to explain `int apples = 3, pears = 5; int* p = &apples;`.
      The spoken step and drawing use those names and values. Follow with
      `p = &pears; *p = 8;`. The arrow moves to pears, pears becomes 8, and
      apples stays 3. Repeat through the typed and spoken question controls.
- [ ] Draw a 2D vector projection and a 3D wireframe cube in the canvas alongside the editor.
      Rotate the cube and check the local and world axes. Each caption and
      spoken explanation matches the visible step. Pause, replay and dismiss
      work from the panel while the overlay remains click-through.
- [ ] Select Local X and ask “Why did that one move?” by voice and chat. While answering, keep the selected axis locked. Verify the related answer preserves the pose, the control unlocks and an unrelated question receives no axis context.

- [ ] Sandboxed examples render diagrams, plots, and interactive content.
- [ ] The sandbox cannot reach the host, filesystem, network, or parent DOM.
- [ ] Malformed or hostile model-generated visual content is rejected or
      safely contained.
- [ ] Resource, size, execution-time, and navigation limits are enforced.
- [ ] Visuals remain usable in the panel and after restart where persistence
      is intended.
- [ ] Check malformed SVG, parent access, network requests and an infinite loop. Chat stays responsive, the host receives errors and the visual respects the active theme.

## M7 — router and privacy

- [ ] Run the same labelled screenshot question on local Gemma with Unreal open.
      Record targeting accuracy and memory usage. Compare cold and reused prompt
      prefixes on identical follow-ups. Record first-token time, cache hits, output
      tokens and answer correctness. Replay and rotation should issue zero requests.
- [ ] Router selects the configured tier and provider for each request.
- [ ] Verification catches incomplete or incorrect answers.
- [ ] Escalation follows the configured policy and requires confirmation where
      appropriate.
- [ ] Local-first behavior never sends data remotely without the intended
      policy and user indication.
- [ ] Router decisions and errors are logged locally without message text,
      screenshots, audio, or credentials.
- [ ] Provider failure, cancellation, retry, and fallback do not duplicate
      messages or tools.
- [ ] Run 40 prompts spanning easy, medium, hard, visual and coding tasks. Compare expected tier ranges and report changes after each rule edit. Check blocked remote screenshot sends, user pins, cost warnings and explicit escalation. Record model file, vision support and local latency separately from cloud charges.

## M8 — polish and onboarding

- [ ] Open **Settings → Appearance** with the keyboard. Choose each theme, check
      both windows and the lesson drawing, then relaunch with a saved theme.
      Repeat with Windows animations turned off and at mixed display scales.
- [ ] Keep the canvas closed for an ordinary typed reply. With narration muted, send `Explain this: int score=42; int* p=&score; *p=64;` in main chat. The canvas opens without activating. **Next** changes `score` from 42 to 64, then **Previous** restores 42. Check every drawn cell and the controls at 320 × 240.
- [ ] Choose **Open drawing canvas** from the tray. Draw with a mouse or pen, resize, hide and reopen. The strokes stay aligned with the diagram. Undo and Clear ink affect your marks. Dismiss the lesson and draw on the empty sheet.

- [ ] Open the planned edge workbench from Unreal using the pointer and keyboard.
      Replay a lesson, preview a pinned reference, then dismiss the workbench.
      The same lesson remains on screen and the editor receives input again.
- [ ] First-run onboarding explains providers, keys, local endpoints, capture,
      voice, privacy, and permissions accurately.
- [ ] Every setting has keyboard navigation, visible focus, labels, and useful
      validation errors.
- [ ] Light/dark themes, contrast, reduced motion, narrow widths, and DPI
      scaling remain usable.
- [ ] Empty, loading, error, cancelled, and offline states are understandable.
- [ ] Settings migrations preserve valid data and reject corrupt data safely.

## M9 — app profiles

- [ ] Rider profile matching and knowledge-base behavior work with pasted code
      or user-selected screen context. Switching apps selects the appropriate profile.
- [ ] Complete three guidance tasks across Unreal, Rider and PyCharm. Verify fallback and clear context on project changes. Record inaccurate placements.

## M10 — packaging and release

- [ ] Release package contains the executable, UI, themes, WebView2
      prerequisites/documentation, notices, and license.
- [ ] Installer installs, upgrades, repairs, uninstalls, and preserves or
      removes user data according to the documented policy.
- [ ] Installed app starts from a path containing spaces and non-ASCII
      characters.
- [ ] Installer and binaries are signed if signing is part of the release.
- [ ] Fresh-machine install works on supported Windows 10 and Windows 11.
- [ ] Release package contains no build paths, test keys, debug symbols,
      temporary files, or development-only endpoints.
- [ ] `THIRD_PARTY_NOTICES.md` matches shipped dependencies and vendored files.
- [ ] README, STATUS, screenshots, version information, and installer metadata
      agree.
- [ ] Scan the working tree and history for credentials and personal paths, including spikes, scripts, settings and logs. Report proposed redactions to the owner before applying them. Check ignored build, IDE and profile files.
- [ ] Match dependency versions and redistribution terms to package metadata, including vendored libraries, WebView2 and spike code. Flag any conflict with the MIT license.
- [ ] Check clean-machine build and run instructions, privacy disclosure and the independence statement. Verify F12 and the default context menu are unavailable in Release.

## Final sign-off

- [ ] All automated tests pass in Debug and Release.
- [ ] All applicable manual checks above are complete or explicitly marked
      **UNTESTED** in `STATUS.md`.
- [ ] Known limitations, machine details, dates, and test evidence are recorded
      in `STATUS.md`.
- [ ] No unreviewed changes, generated artifacts, secrets, or unexpected files
      remain in the release tree.
