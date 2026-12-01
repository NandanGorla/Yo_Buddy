# Buddy testing checklist

This is the consolidated end-to-end checklist for the owner to run after the
planned milestones are implemented. Check an item only after performing it on
the target build, and record the date, build/configuration, Windows version,
hardware, and result in `STATUS.md`.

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
      settings files, UI state, logs, requests, or crash output.
- [ ] HTTP is accepted only for loopback; HTTPS certificate validation and
      redirect refusal work for remote providers.

## M4 — overlay, capture, and drawing

- [ ] Select Show Buddy, move to each edge and finish or cancel a voice session.
      The ring stays visible. Draw demo shows an arrow, a rectangle and a pulsing
      circle over the underlying app. Clear removes all three and the manual ring.
      Compare the physical display with a Buddy capture in which the marks are absent.
- [ ] Run the desktop regression separately with `buddy_tests "[.overlay-window]"`.
      It reads the ring and outline pixels from Buddy's own layered window.
- [ ] On first opening the capture picker, Window is selected. Exercise Entire
      screen with two harmless test windows side by side and review the difference.
- [ ] Approve a crop for a typed draft, then ask a separate spoken question.
      Only the intended draft can send the approved pixels to the reviewed destination.
- [ ] Cancel a deliberately delayed capture and immediately start another.
      Only the second preview appears and the main window stays responsive.

- [ ] Direct2D overlay is topmost, non-activating, click-through, and a tool
      window.
- [ ] Overlay is excluded from capture with `WDA_EXCLUDEFROMCAPTURE`.
- [ ] Overlay placement and rendering work at high DPI and across monitors.
- [ ] Arrow, circle, highlight, label, and pulse commands render correctly.
- [ ] Malformed, out-of-range, excessive, and hostile drawing commands are
      rejected safely.
- [ ] Buddy indicator follows the mouse without noticeable CPU usage or focus
      changes.
- [ ] Captures occur only after explicit user action.
- [ ] Monitor and window capture returns correctly downscaled frames.
- [ ] Default and user exclusion lists work, including password-manager
      windows.
- [ ] Screenshot review shows the active provider/destination; the image stays local until
      explicit approval, and changing the provider clears a staged capture.
- [ ] Captured frames do not contain Buddy's overlay or panel.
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
      and Windows Settings; record hit rates by layer and application.
- [ ] Record the acceptance threshold and document where vision-only pointing
      is weak.
- [ ] Confirm exclusion lists and send preview apply to every captured frame.
- [ ] Confirm the product does not claim that password fields are never
      captured.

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
- [ ] Dictate the same Unreal questions with Handy and Buddy while the composer is
      focused. Record term corrections, time to editable text and accidental sends.
      For planned streaming speech, interrupt between sentences and during playback.
      The next question must never play the previous answer's queued audio.
- [ ] Push-to-talk starts only on the configured press and stops on release.
- [ ] Open the drawing canvas and sketch without starting the mic. In the planned explicit
      toggle mode a second press stops recording. In hold mode an ambiguous key
      release ends recording. Test both with an elevated foreground window.
- [ ] Pressing the shortcut during a transcription does nothing and the UI stays responsive.
- [ ] Cancel voice (tray and UI) drops a recording, abandons a transcription and stops speech.
- [ ] Quitting while recording sends nothing to the transcription server.
- [ ] A spoken question while a reply is running, or with no model or key, shows why it was
      not sent.
- [ ] Recording never starts without explicit press or toggle.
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
- [ ] Record cold and warm release-to-first-audio and interrupt-to-silence times.
      Try interrupting while a drawing and its narration are in progress.
- [ ] Starting a recording stops speech that is still playing.
- [ ] A recorded sample completes the voice flow: speak, transcript, answer,
      caption, and spoken response.
- [ ] Test with an elevated foreground application and record the result.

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

## M9 — app profiles

- [ ] Rider profile matching and knowledge-base behavior work with pasted code
      or user-selected screen context. Switching apps selects the appropriate profile.

## M5c — desktop actions

- [ ] Ask for an explanation and confirm Buddy only guides. Then request one
      action on a named control in a Buddy-owned test window and verify its effect.
- [ ] Change the target or cancel after preview. Verify zero invocations. Repeat
      a completion callback and verify that a successful action happened once.

## M6 — mentor drawings and visuals sandbox

Run `buddy_tests "[lesson]"` for parsing and chat control checks.
On Windows, `buddy_tests "[.lesson-display]"` checks the changing arrow and
value on the native overlay test fixture. `buddy_tests "[.lesson-desktop]"` sends a chat
question with a scripted model response and waits for two real Kokoro
utterances and their corresponding drawing steps.

- [ ] Ask Buddy to explain `int apples = 3, pears = 5; int* p = &apples;`.
      The spoken step and drawing use those names and values. Follow with
      `p = &pears; *p = 8;`. The arrow moves to pears, pears becomes 8, and
      apples stays 3. Repeat through the typed and spoken question controls.
- [ ] For the planned geometry lessons, draw a 2D vector projection and a 3D wireframe cube in the canvas alongside the editor.
      Rotate the cube and check the local and world axes. Each caption and
      spoken explanation matches the visible step. Pause, replay and dismiss
      work from the panel while the overlay remains click-through.

- [ ] Sandboxed examples render diagrams, plots, and interactive content.
- [ ] The sandbox cannot reach the host, filesystem, network, or parent DOM.
- [ ] Malformed or hostile model-generated visual content is rejected or
      safely contained.
- [ ] Resource, size, execution-time, and navigation limits are enforced.
- [ ] Visuals remain usable in the panel and after restart where persistence
      is intended.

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

## M8 — polish and onboarding

- [ ] Open **Settings → Appearance** with the keyboard. Choose each theme, check
      both windows and the lesson drawing, then relaunch with a saved theme.
      Repeat with Windows animations turned off and at mixed display scales.
- [ ] Keep the canvas closed for an ordinary typed reply. With narration muted, send the pointer example in main chat. The canvas opens without activating. **Next** changes `score` from 42 to 64, then **Previous** restores 42. Check every drawn cell and the controls at 320 × 240.
- [ ] Choose **Open drawing canvas** from the tray. Draw with a mouse or pen, resize, hide and reopen. The strokes stay aligned with the diagram. Undo and Clear ink affect your marks. Dismiss the lesson and draw on the empty sheet.
- [ ] Compare cold and warm Heart playback at the same speaking rate. Record time to first audio separately from chat generation. Check the prepared second step, then repeat with pause, mute and a voice change.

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

## Final sign-off

- [ ] All automated tests pass in Debug and Release.
- [ ] All applicable manual checks above are complete or explicitly marked
      **UNTESTED** in `STATUS.md`.
- [ ] Known limitations, machine details, dates, and test evidence are recorded
      in `STATUS.md`.
- [ ] No unreviewed changes, generated artifacts, secrets, or unexpected files
      remain in the release tree.
