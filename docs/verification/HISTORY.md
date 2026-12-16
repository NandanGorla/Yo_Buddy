# Buddy engineering history

These records reflect the build and decisions on each date. Some earlier designs have since changed. Use [current status and decisions](../../STATUS.md) for today's behavior and [the roadmap](../planning/RELEASE_ROADMAP.md) for future work.

- **Pointing** · [Original assignment](#earlier-pointing-assignment-7-december-2026) · [Implementation plan](#pointing-implementation-plan-10-december-2026) · [Model results](ai-directed-pointing-2026-12-12/report.md)
- **Drawing** · [December tests](#m21-drawing-checks-on-local-gemma-15-december-2026) · [Pointer baseline](#pointer-baseline-2-december-2026) · [Canvas and audio timings](#drawing-canvas-and-local-voice-latency-2026-12-01)
- **Implementation reports** · [Shell](#m15-report-2026-11-15--built-awaiting-owner-check) · [Providers](#m2-report-2026-11-15--built-awaiting-owner-check) · [Voice](#m3-implementation-progress-2026-11-15) · [Overlay](#m4-progress-2026-11-15--in-progress)
- **Baseline** · [Development environment](#dev-environment-2026-11-14) · [Verification log](#verification-log) · [Original briefs](#original-implementation-briefs)

## Window capture check (16 December 2026)

Debug and Release each passed 37 focused cases plus two desktop overlay tests. A separate Release-linked test window on a single 1920 × 1200 display at 125% produced a 240 × 120 frame from a 480 × 240 source in 242 ms. All 21,364 sampled pixels matched, no red overlay pixels appeared and foreground focus stayed unchanged. This was one window capture with a successful PNG encode. Whole-monitor self-exclusion, preview-to-send pixel equality, protected content, hot-plug and physical mixed-DPI behavior remain open. See [the fixture checklist](../../TESTING.md#capture-isolation-and-region-checks).

## Pointing implementation plan (10 December 2026)

The first user check is finding Obsidian from either the chat composer or the voice shortcut. The selected local model receives the complete request and permitted visible control IDs. Buddy can point to a direct target, point to an intermediate control, or ask for clarification. The user takes the action. See [the assignment](#earlier-pointing-assignment-7-december-2026) and [the acceptance checklist](../../TESTING.md#single-step-cursor-pointing).

### Engineering baseline, 10 December 2026

The architecture and independent code reviews agree that `/point` contains the existing loopback model selector. Natural locator phrases currently use exact label lookup, and indirect requests reach ordinary chat. Manual Next uses the original window and the current user-named label. Preserve that behavior when changing single-step pointing.

The P0 fixes are in the working tree. `AppController::begin_pointing` rechecks the current title against the captured exclusion policy after focus handoff and before sending the candidate list. The opt-in desktop fixture renames its target to an excluded title during handoff and expects zero model requests. `OverlayWindow::update_indicator` uses the full monitor bounds for taskbar targets and preserves the verified icon center. The opt-in taskbar fixture checks rendered ring pixels at that center, rather than only the requested coordinate. These desktop checks still need to run.

### Priorities and ownership

| Order | Change | Acceptance evidence |
| --- | --- | --- |
| P0 | Controller owner checks current foreground identity and exclusions before transmitting labels, and invalidates in-flight observation when policy or provider changes. | Rename the target to an excluded title during handoff. The transport receives zero requests. Run the existing local-provider and cancellation checks. |
| P0, independent | Overlay owner places the taskbar ring at the verified icon in monitor coordinates. | Exercise bottom and side bars, monitor offsets and return to cursor. Check the ring center on Buddy’s own paint surface or record the limit of available display evidence. |
| P1 | Grounding owner enumerates permitted active-window and Explorer controls, including a verified Start or Search when available. Keep identity and geometry on the host. | Reject obscured, moved, replaced, excluded and ambiguous targets. Handle mirrored bars without duplicate selections. |
| P1 | Controller uses a bounded intent decision on the configured provider for indirect typed and spoken navigation, then reuses the verified pointing path. Preserve the full utterance; keep the intent request text-only; recheck provider, policy, window and selected control. | Fake-provider tests cover navigation paraphrases, ordinary chat, typed and transcript paths, errors and cancellation. A live local Gemma prompt check covers direct, absent and intermediate synthetic controls. See the [12 December verification report](ai-directed-pointing-2026-12-12/report.md). |
| P2 | Lead verifies the combined candidate in isolation, obtains an independent model review, and records results. Significant merges still require owner approval. | Debug and Release standard suites pass. Live local Gemma selected direct and Search-intermediate fixture controls and abstained on unrelated controls. The opt-in desktop and taskbar fixtures could not verify a target on this host; actual overlay position, physical hotkey and microphone remain unverified. |

The owner approved voice-first pointing through the configured active provider, subject to capture exclusions, compact permitted control metadata and host-side target verification. Indirect intent routing asks a text-only decision before enumerating controls. Both P0 fixes are retained. The initial baseline remains the current working tree at `0bf5618` plus its local changes; the earlier Debug filters of 7 pointing cases (45 assertions) and 64 guidance, grounding and voice cases (353 assertions) predate this implementation.

## Earlier pointing assignment (7 December 2026)

The owner wants the selected AI to interpret the full typed request or microphone transcript and give the next direction. The prefix-and-label lookup in the working tree is the baseline to replace. Dot’s assignment is one pointing step. Start with local Gemma and the Obsidian taskbar case before taking up other milestone work.

Give Gemma the complete utterance and a compact list of permitted, currently visible controls with IDs. It can select the requested app directly, guide the user to a relevant intermediate control such as Start, or ask a short clarification. Buddy verifies the selected control against the current desktop before pointing. The user performs the action. One brief spoken or near-cursor cue is enough. Record the model call and its latency. The earlier zero-call measurements remain evidence for the label lookup only. Physical-microphone acceptance for AI-directed pointing is open.

## Full roadmap implementation checkpoint (6 December 2026)

The owner approved the full roadmap. Work through the gates in dependency order. Prior single-pointing fixes stay in place and live microphone accuracy remains open. Do not treat earlier fixture success as a pass on the physical microphone.

- M5a manual preview: the user can name controls in order, with a fresh Windows control lookup on each manual Next. Buddy reads and points to a verified visible control, without taking focus, moving the physical cursor or clicking. Missing or ambiguous targets are not skipped.
- M5a groundwork: reject cross-observation/stale guidance callbacks, cancel through a stop token, reject unknown or invalid element IDs, and map cropped/downscaled OCR and vision boxes back into screen pixels before assigning merged IDs.
- Verification: all 297 standard Windows tests passed, including stale observation and crop/scale fixtures. The opt-in two-step desktop fixture did not pass consistently: some runs lost the foreground and others did not get a verified label. Do not deploy or mark the manual guide accepted until that is resolved. The previously running Debug app was left alone.
- Still needed for full M5a: consented region picker and real deployment OCR/vision validation, goal-based single-step suggestions on fresh observations, acceptance in at least two real apps, and per-layer pointing measurements.
- Full-project clarification: Mentor is first to release, not the whole project. The Desktop, Intelligence, Agent, Automation, Advanced and packaging lanes remain in scope, with their separate acceptance gates.
- M8.1 Desktop activity feed core: added bounded typed state, priority (permission before voice, lesson and timer), expiring entries, scoped snapshots, revision coalescing and cancellation. The 1,000-event permission visibility fixture passed. Still needs real window/producer integration and release/physical checks.
- After hardening manual guidance to match only exact labels inside its original window, 299 standard Windows tests passed. The opt-in foreground fixture still fails: the expected fixture button center can hit a different desktop window even while the fixture reports foreground. Keep this test separate from passing standard tests. No app restart or deployment. The OpenWhisper/Parakeet comparison is documented in TESTING.md; no installation or benchmark has been performed.
- Subsequent roadmap milestones remain open unless separately listed as accepted. No new user permission to execute or share screenshots was inferred from roadmap approval; gate those capabilities independently.


**Earlier pointing checkpoint, 6 December 2026.** The owner later approved the whole app, lifting the pointing-only work restriction. For physical pointing acceptance, start with "Where is Obsidian?" through the normal voice shortcut with the taskbar icon visible.

The [pointing audit](natural-pointing-2026-12-06/report.md) passed with synthetic speech. The owner’s physical-microphone trial remains open. In one attempt Buddy displayed “Where, where is obsidian?” and returned a geology lesson and illustrated walkthrough. The pointing handler expects the opening “where is” and the repeated word sent this request to general chat. A visible target should receive a ring and at most a brief cue. A missing or ambiguous target should receive a short failure cue or clarification. See the [single-step pointing check](../../TESTING.md#single-step-cursor-pointing).

The final end-to-end test checklist is maintained in [TESTING.md](../../TESTING.md). This file records
the results and remaining **UNTESTED** items; it is not replaced by the checklist.

## Local voice target hints (7 December 2026)

Spoken pointing still requires a verified exact visible target to move Buddy's ring. After an exact miss, a small list of visible active-window buttons and Explorer taskbar labels stays local. A unique close label can prompt a new spoken request; ambiguous and distant alternatives do not trigger a ring. No screen-derived label is sent to the speech or chat backend by this clarification path. The repeated opener "Where, where is ..." remains on the pointing route.

The isolated Debug preview built successfully and passed 302 standard tests. After the desktop fixture was updated to use per-monitor DPI awareness and first verify the test button was unobstructed, its 27 assertions passed: exact "Display" pointed, "Dispaly" requested a repeat without pointing, and the same foreground and zero reply model calls were confirmed. This used controller-supplied transcripts, not a physical mic or a speech-engine benchmark. The normal Buddy build was not replaced. Moonshine/Parakeet remain candidates; the recognizer was not changed.

## Managed local Whisper (6 December 2026)

Buddy offers optional speech setup on first hotkey use when no suitable custom endpoint is configured, and from its tray menu. The official pinned Windows helper runs with the cached, verified Whisper Base model on a CPU-only loopback listener that Buddy owns. The installer does not change chat or narration settings. Explicit external localhost speech remains available.

An isolated Debug instance started the helper automatically, got HTTP 200 for readiness, and transcribed a synthetic WAV through the Buddy-compatible route in 1.21 seconds. Normal Quit removed the child. The initial standalone endpoint check took 0.77 seconds. These are single synthetic-clip timings, not physical microphone or release-to-answer measurements. Spoken pointing is separate work.

## Cursor companion - explicit single-step pointing (6 December 2026)

Use /point followed by a goal from Buddy chat with the Local server selected. Buddy hands focus back to the selected window, uses Windows control labels to ask the loopback model for an ID, and checks the bounds and window again before moving the existing companion. No screen pixels, edit values, automated clicks, or system pointer motion. Unknown targets, changed windows, and remote providers are rejected. Pointing clears when the window changes or the hold ends.

In a synthetic Windows Settings window, live local Gemma chose Display and the Debug overlay reported painting the companion at the target. The pointer position did not change during that check. Buddy abstained on a Bluetooth control that was not present. Losing foreground cleared the point. The external pixel probe did not verify the layered ring independently, and broader app, display, and timed-return acceptance remains open. This is not multi-step guidance or periodic screen observation.

## M2.1 drawing checks on local Gemma (15 December 2026)

Buddy now fits a standalone mesh at a stable scale through rotation. Single-step requests can use a closed cycle layout, a two-hand dial or a midpoint comparison that brackets the chosen half. Long captions scroll to preserve drawing space.

The fresh baseline passed 1/5 fixed questions. The updated run passed 4/5 and both held-out ranges. The search diagram showed the right cells with a broken label. After fixing the label fields, the original and reversed searches both passed the focused retry. The Venn diagram took one automatic repair. Text-only and Stop cleared the canvas without stale output. First visible geometry for the five successful drawings took 20.7–29.5 seconds.

[Screenshots, timings, failed attempts and test environment](m2.1/2026-12-15/report.md). Both builds passed all 324 standard cases. All three JavaScript tests and nine offline geometry checks passed. The run used a muted local profile. Real microphone input, spoken delivery, other providers and broader accuracy remain unverified by this check.

## M2.1 - C02 ordered-range retest (6 December 2026)

The prior Windows run showed that a syntactically valid sequence can disagree with its narration, for example selecting all seven values while describing just the right-hand subset. The prompt now asks for the post-step endpoints by value before encoding them as indices. For focused ordered lists, the validator rejects a bracket crossing the focus when its caption explicitly places the retained items strictly on one side. This uses the existing single repair, without a topic-specific solver or a silent fallback.

On the same Debug build, local Gemma passed the original binary-search drawing (8 marked, 10/12/14 retained, 19.2 s, one call), the Venn intersection (33.2 s, one repair), and both held-out ordered lists (20.1 s and 6.9 s, one call each). The water-cycle scene lacked a complete directed cycle; the rotatable prism's nine edges covered only about 5 by 4 canvas units; the clock had a detached hour hand. Text-only and Stop both cleared the canvas; Stop did not retry. Debug and Release each passed 282 registered tests.

[Rendered geometry, safe fixture responses and timings](m2.1/c02-2026-12-06/results.json). Result: 2/5 fixed questions and 2/2 held-out questions met the recorded checks. The targeted ordered-range run passed, but M2.1 is not accepted. No further tuning was attempted. Wait for the owner's next decision.

## M2.1 — drawing integration check (5 December 2026)

**Retest after the marker fixes.** Three ordinary chat requests each drew a usable scene on the first local call. The [unequal circles](m2.1/dec05-retest/unequal_radii-1.png) had radii 100 and 80 with a large two-stroke X inside both. The marked straight lines met exactly at the dot centre. On the [park map](m2.1/dec05-retest/footpaths-1.png) the crossing was within the dot. First geometry appeared after 22.4, 23.6 and 17.2 seconds respectively. Narration was muted. The independent PowerShell suite matched all nine expected outcomes.

On the same build the water cycle, rotatable triangular prism and clock met their geometry checks. Binary search explained the remaining values correctly but highlighted only 10 and 12, leaving 14 outside. Set intersection needed one repair and displayed both a text X and a stroked X. The text fit but two stroke tips extended beyond the circle. The native parser now checks this duplicate-marker case. Text-only chat and cancellation cleared the lesson. The [eight live results](m2.1/dec05-retest/results.json) retain the pre-correction set result and the rendered geometry, timings and screenshots.

The [final set rerun](m2.1/dec05-retest/sets-final.json) drew two circles and one text X, fully inside both, on the first local call (24.7 s). The PowerShell checker passed the new output. Both full native suites passed 272 tests, including 14 drawing tests. The other four fixed questions were last run on the preceding build. The final set check used the cached model on a temporary offline server because the usual endpoint was unavailable.

**Earlier integration run.**

The [set intersection recheck](m2.1/sets-recheck.png) shows X inside the shared region. The original failing run is preserved below. The drawing suite passed in Debug and Release, with 12 cases and 397 assertions each.

Two fresh questions went through ordinary chat with the local Gemma 4 12B model and narration muted. When asked for different-sized circles and a large X, Buddy displayed equal radii on the first trial. On the repeat, the model supplied radii of 100 and 80 and two crossing strokes whose endpoints cleared both circle edges by at least 10 units. The validator rejected the strokes because each exceeded 45 units. A separate request for crossing lines produced a dot at their exact crossing, but the validator demanded two overlapping regions. Both rejected drawings exhausted the single repair and left the canvas empty. The [trial record](m2.1/integration-2026-12-05.json) includes the prompts, build hash, proposed drawings and repair diagnostics.

**Outstanding gate.** Accurately draw the full selected range on the actual canvas. Keep the initial failures when repeating the five fixed questions. Owner acceptance remains open.

## M2.1 — live Gemma drawings (3–4 December 2026)

**Manual acceptance pending. Four of five fixed questions passed the final live canvas check.** Gemma supplied the explanation and geometry through the ordinary chat composer. The fifth answer was factually correct in text and visibly wrong in the drawing. The five prompts and relationships were fixed before tuning. No topic detector or fallback pointer drawing was added.

| Question | What appeared on the actual canvas | First scene | Calls |
|---|---|---:|---:|
| [Binary search](m2.1/search.png) | Pass. The row shows seven values, midpoint 8 and the remaining region covering 10, 12 and 14. The numerical and midpoint labels are close together. | 30.9 s | 1 |
| [Water cycle](m2.1/cycle.png) | Pass. All three processes have labels and arrows, including a return from precipitation to evaporation. The caption identifies bodies of water as the source. | 22.3 s | 1 |
| [Triangular prism](m2.1/prism.png) | Pass. Six vertices, two triangular ends and three connecting edges. The nine edges remained connected after a [local rotation](m2.1/prism-rotated.png). | 25.7 s | 1 |
| [Clock at 3:00](m2.1/clock.png) | Pass. The hands share a centre. The minute hand goes 116 units up and the hour hand goes 82 units right. | 21.7 s | 1 |
| [Set intersection](m2.1/sets.png) | Fail. The centre distance was 180 and the two radii were 90 each. The circles touch at one point. The requested overlapping region containing X is missing. | 21.9 s | 1 |

**Runtime and method.** The original service at port 9931 served the first trials and later went offline. The final run used the same cached Google Gemma 4 12B IT QAT Q4_0 model with llama.cpp b12024, one CUDA slot, a 32,768-token context and a temporary loopback port. The isolated server used the owner's reasoning settings with text-only input, without the image projector or agent tools. Each question started in a fresh muted Debug profile, used normal Send, and was checked in the rendered WebView canvas. First scene measures submit to a paint callback after geometry arrived. Server-reported generation was about 49–56 tokens/s. The [recorded results](m2.1/results.json) include the tested executable hash, exact prompts, visible model output, first content timing, generation counts and controls.

**Changes and failure history.** The initial search request exceeded the diagnostic proxy's 100-second deadline. Disabling thinking experimentally produced fast JSON but also a cube with a loose triangle in place of a prism. The shipped code instead bounds thinking for recognised Gemma 4 structured drawing requests and preserves normal chat settings. A rejected schema can fall back once. Generic server failures do not trigger this retry. The canvas supports deterministic cyclic and indexed sequence layouts, paints labels above shapes, and clears stale lessons on failed or cancelled replacements. The sequence layout has automated coverage. Gemma chose basic boxes and labels for the final search question. Earlier runs produced incorrect geometry even on cases that passed in the final run. One intermediate UI test timed out while observing the page. The final run completed each case in an independent app profile. [llama.cpp b12024 request parsing](https://github.com/ggml-org/llama.cpp/blob/b12024/tools/server/server-common.cpp)

**Controls and regression suite.** After the final diagram, an explicit text-only reply cleared the scene. Stop cancelled the next drawing, left the scene empty and caused no second request. Debug and Release each passed 268 default tests (8,170 assertions), including the local provider, fallback, cancelled/failed replacement and new layout tests. No paid inference or voice calls were made. Speech-to-picture timing, physical listening and stability across repeated random generations remain unverified here.

The original run led to the overlap validation and fresh checks recorded above. Owner acceptance remains open.

## Pointer baseline (2 December 2026)

The Windows app was checked with three typed prompts and scripted local replies on 2026-12-02. With `int copper=7, tin=9; int* slot=&copper; slot=&tin; *slot=12;`, the canvas showed three steps. The arrow moved from copper to tin, then tin changed from 9 to 12 while copper stayed at 7. Requests to draw a right triangle with legs 3 and 4 and to draw a rotating cube both produced chat replies and left the canvas closed. Repeat these geometry prompts as the drawing features land, checking the side lengths and axis rotation on the canvas. This run exercised drawing behavior with narration muted.

## Drawing canvas and local voice latency (2026-12-01)

The owner clarified that the floating panel is the drawing surface. It has its own page, receives the complete illustrated step, and supports freehand ink, Undo and Clear ink. The tray and Settings offer **Open drawing canvas**. A supported pointer example reveals it without requesting keyboard focus. Ordinary conversation stays in the main window. The voice shortcut starts recording. Cursor and short captions continue on the desktop overlay. Ink lasts for the current app session. General model-directed geometry and 3D remain M6 work.

Kokoro now keeps its CPU model loaded, starts warming it when the user opens chat, starts recording or sends a question with Kokoro enabled, and sends audio to Windows as sentences finish. For a saved walkthrough it prepares at most one upcoming step locally. Mute and changing the selected voice discard prepared audio. On this PC at the default Heart rate, one three-sentence sample went from 7.5 seconds to first audio output with the one-shot helper to 1.5 seconds with the warm helper. A single pointer sentence went from 4.4 to about 2.5 seconds. These measurements start when the narrator receives the text. Chat still waits for the model to finish answering before submitting narration.

A separate Windows test profile exercised the full UI with a scripted answer. A plain reply kept the canvas hidden. The pointer example opened it with the foreground window unchanged. The diagram stepped between 42 and 64, accepted mouse strokes over the shapes, and preserved them across hide and reopen. Undo, Clear ink, Draw demo, theme switching and the controls at 320 × 240 passed. In two fresh sessions with real Heart output the first pointer line took 4.0–4.2 seconds from requesting speech to handing audio to Windows. The prepared second line took 20–23 milliseconds. The next diagram appeared after the first line finished. This uses a local scripted chat reply and does not measure Gemma or OpenAI response time.

Debug and Release each passed 258 default tests (7,801 assertions). The real Windows playback and two-step audio tests passed 13 additional assertions. The CLion build also completed.

The owner confirmed a real OpenAI text reply. The main window retains its capture and pointer starters, settings navigation and five theme presets. The earlier visual review used Damir Sokolovsky’s [Unslop](https://github.com/heydamir/unslop). Mixed-DPI and sustained real-editor use remain owner checks.

## Optional ElevenLabs narration (2026-11-27)

Kokoro Heart remains the default. Under Speech output, users can save an
ElevenLabs key in Windows Credential Manager, choose an account voice or enter
its ID, and use that voice for previews, chat and lessons. Flash v2.5 delivers
24 kHz audio in chunks. Buddy starts the Windows audio device as chunks arrive
and displays the time to first playback in Settings. The chat provider and
microphone settings are independent of this choice.

Debug and Release each passed 258 tests (7,783 assertions). Three additional
Windows audio tests passed (23 assertions). With a simulated ElevenLabs stream
held open, playback began before the response ended. Cancellation stopped the
stream, and replaying a completed lesson line reused its audio. The same run
covered real Kokoro Heart playback and lesson advancement. The CLion app was rebuilt.

Heart took 4.15–4.25 seconds to prepare the default preview in three local runs.
Live ElevenLabs voice quality and first playback on the owner's connection still
need an account-backed preview. Ordinary chat currently waits for Gemma to
finish its reply before requesting narration. Starting at the first complete
sentence and timing the caption to playback remain planned.
[ElevenLabs latency guide](https://elevenlabs.io/docs/eleven-api/guides/how-to/best-practices/latency-optimization)

## First narrated pointer lesson (2026-11-27)

Buddy can draw one integer pointer and up to four named integers from a chat
example. Reassigning the pointer moves the arrow. Writing through it changes
the displayed value of the current target. Each step has a matching caption
and local Kokoro narration. Pause, replay and manual stepping use the saved
lesson. The [two-message example](../../README.md#try-a-narrated-pointer-lesson)
works from the main chat or a spoken question.

Debug and Release each passed 255 default tests (7,735 assertions). Two
additional Windows desktop checks passed (19 assertions) against the rebuilt
CLion copy. One measured arrow and value changes on the click-through overlay.
The other sent a chat question, used a scripted model reply, and played two
Heart narration steps through the audio device as the drawing advanced.
The configured Gemma endpoint was offline, so a live Gemma reply and the
owner's listening check remain open. The next drawing examples in
[M6](../planning/RELEASE_ROADMAP.md#m6-and-m91-lesson-checks) are a 2D vector projection and a rotatable 3D cube.

## Bundled Kokoro narration (2026-11-27)

Buddy launches a packaged CPU narrator for voice previews, captions and spoken replies.
Heart is included. Settings lists all 28 English Kokoro voices and downloads each
additional 510 KiB pack on demand. The host verifies a pinned SHA-256 before atomically
installing a voice and saving the selection. A failed install preserves the active voice
and rate. Previously saved Kokoro IDs are recognized during profile loading. Older
Windows or Piper settings use Heart. The previous speech-server and fallback entries
below describe earlier builds.

The native integration test synthesized Heart without a server. The Settings acceptance
test downloaded Bella over HTTPS, restarted the controller and synthesized Bella
offline. All 28 catalog digests matched the corresponding slices of the reference
voice table. Debug and Release each passed 251 default tests (7,678 assertions),
including repair of a missing Heart pack. The Release live-download test passed, and
the rebuilt CLion app's narrator started Heart on the Windows audio device and muted
within the one-second test bound. Perceived quality on a full lesson alongside Gemma
is an owner listening check.

## OpenClicky voice and mentor workflow review (2026-11-26)

- HeyClicky is the primary interaction reference. Its changelog documents a
  realtime voice model upgrade, spoken captions, narrated 2D sketches and
  rotatable 3D figures whose parts accept follow-up questions. The website
  lists a limited free tier and higher paid allowances. The reviewed product
  pages do not document connecting a user-run Gemma server. Buddy's proposed
  first demo uses local Gemma for an explanation and an independently chosen
  local voice for narration. The delivery order covers the named apps in
  [the product references](../planning/PRODUCT_REFERENCES.md).
  [HeyClicky changelog](https://www.heyclicky.com/changelog) · [HeyClicky plans](https://www.heyclicky.com/#pricing)
- The Windows OpenClicky playback log on the test PC reported first audio from
  the account voice. Its public backend tries ElevenLabs first when available,
  with a configurable voice ID that defaults to Rachel. It can use OpenAI
  speech, defaulting to `gpt-4o-mini-tts` with Marin, when ElevenLabs is
  unavailable. The app log identifies the account route and cannot identify
  which upstream voice spoke a particular sentence. Buddy's last verified
  preview used local Piper Amy. Use the same short lesson to compare these
  voices with local Kokoro before choosing Buddy's preferred narrator.
  [OpenClicky speech backend](https://github.com/prasanthsasikumar/openclicky/blob/66240278a3204b2c41b3a8f5a67d98958c0936fd/backend/src/tts.ts#L51-L118) · [ElevenLabs voice ID example](https://elevenlabs.io/docs/api-reference/history/get)
- Generated the same C++ pointer explanation locally on CPU with Kokoro v1.0
  INT8 and sherpa-onnx v1.12.20. Heart ran 10.6 seconds and Emma ran 11.5
  seconds. Both files in `build/voice-preview/` passed a 24 kHz mono PCM and
  non-silence check. The owner liked Heart. Standalone recordings of Bella
  (10.7 s), Nicole (13.4 s), Michael (11.8 s) and George (12.9 s) passed the
  same checks on that lesson. The in-app listening check remains open.
  [Kokoro model and speaker IDs](https://k2-fsa.github.io/sherpa/onnx/tts/pretrained_models/kokoro.html)
- Buddy's Draw demo sends fixed geometry. Turning a normal question or a selected
  region into a narrated lesson remains open. The owner observed similar verbal
  explanations and different diagram accuracy from Gemma and a cloud model in
  OpenClicky. Its repository documents 3D figures, but no comparable 3D test
  was run here. M6 now includes a pointer reassignment and a rotating-axis check.
  [OpenClicky drawing implementation](https://github.com/prasanthsasikumar/openclicky/blob/main/docs/draw-stage.md)
- The owner identified the Glance reference as the edge-of-screen Windows
  workbench. The proposed UI keeps the drawing over the selected app and puts
  lesson controls and pinned references at the edge. Region questions,
  narrated drawing and user-requested actions remain part of the same workflow.
  [Glance](https://glancepc.com/en/) · [HeyClicky changelog](https://www.heyclicky.com/changelog) · [Hitodama's description of screen context](https://hitodama.in/legal/privacy/)

## Cursor overlay and speech playback (2026-11-26)

- The affected session logged both overlay button clicks reaching the native host.
  A listening-state change then disabled the manually enabled ring. Manual display
  and microphone listening now have independent state. Direct2D draws into the
  layered window's paint surface at 96 DPI. Timer updates repaint the old and new
  ring bounds and the pulse area, and the ring flips inward at the work-area edges.
- Captions, voice previews and chat replies share one speech path. The affected
  session received no audio from the local server and its Piper engine failed
  with the installed Amy model. Windows speech was the final fallback. Settings
  now offers a Kokoro preset, a saved-voice preview, and the last playback engine.
  An existing `af_heart` setting sends model `kokoro` and voice `af_heart`.
- Reproduced the installed Piper/model crash on a fixed test sentence. The
  compatible version of Amy produced WAV audio with the same engine. The optional
  helper checks both file hashes, synthesizes a test phrase and installs the pair
  side by side. Buddy repairs Windows text-mode line endings in legacy Piper WAV
  output when the resulting file matches its declared binary length.
- Windows 11 Debug and Release each passed 252 default tests (7,719 assertions).
  Each also passed the two opt-in desktop tests (15 assertions), including reading
  the red ring and demo outline from Buddy's own layered surface, clearing the
  drawing, and interrupting a silent audio clip. Rebuilt and reopened the owner's
  CLion Debug app, invoked Show Buddy, Draw demo and Clear through Settings, and
  left Show Buddy enabled. Preview saved voice reported Piper (en_US-amy-medium)
  with the configured server offline after the matching Amy pair was installed.
- The speech server on port 8880 was offline during verification. A live Kokoro
  listening comparison, mixed-DPI displays, an independent observer's check over
  Unreal, and exclusion from a real screen capture remain open.
- Follow-ups are recorded under M3, M6 and M7 in [the roadmap](../planning/RELEASE_ROADMAP.md),
  with owner checks in [TESTING.md](../../TESTING.md). These cover Handy dictation,
  sentence-by-sentence speech, reusable 2D/3D lessons, and local Gemma prompt caching.

## Capture and provider implementation (2026-11-24)

- The capture review names the model and endpoint. An approved image belongs to its originating composer and is consumed once by a typed send carrying its ID. Changing the destination, starting a new chat or reloading the composer invalidates its attachment. A spoken question preserves the pending draft.
- Frame acquisition and PNG encoding run on a worker with its own COM apartment. The UI can continue processing other requests. Destination and policy changes invalidate in-flight previews. The Windows capture frame stays alive through the GPU copy.
- A saved key belongs to the provider and canonical server origin. Key edits carry the displayed endpoint so a stale form cannot apply a secret to a different server. Previous provider-only entries require re-entry for the intended server.
- Rebuilt Debug and Release. The complete default automated suite passed in both configurations, 249 cases and 7,697 assertions each, including the localhost WinHTTP tests. The controller regression used a synthetic frame, a test-owned window, real PNG encoding and mock model requests. The UI protocol accepted four valid outgoing examples and rejected three malformed examples. Interactive capture over a real editor and a real-provider call remain owner checks.

## Mentor design review (2026-11-24, before the implementation above)

| Area | What the review established | Follow-up |
| --- | --- | --- |
| Sharing a screenshot | Window is now the default in the shared UI. A monitor capture checks the foreground window's exclusion status and can include neighbouring windows. Both spoken and typed questions consume the same pending attachment. | Bind the approved pixels and destination to the visible question. A different question, fresh observation or change of destination needs its own attachment. |
| Position of an arrow | UI Automation gives desktop pixel positions. OCR gives positions within the image. Both prototype grounders independently start numbering at 1. An unknown positive ID can reach the display callback with empty bounds. | Carry the window identity, origin, source size and image size with each observation. Convert positions before merging and numbering elements. Recheck the target and discard stale or unknown IDs. [Microsoft UIA coordinates](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-screenscaling) |
| Windows OCR | A standalone PowerShell probe on this machine recognized “Buddy Cube” in a generated 640 × 140 image. The word boxes were (30,36,130,47) and (175,36,107,36). Microsoft documents desktop support with package identity. | Exercise the same fixture through Buddy in the intended install. Compare an external-location identity package before committing to packaging. Offer guidance without OCR when unavailable. [OCR support](https://learn.microsoft.com/en-us/uwp/api/windows.media.ocr) · [External-location identity](https://learn.microsoft.com/en-us/windows/apps/desktop/modernize/grant-identity-to-nonpackaged-apps-overview) |
| Providers and keys | The host retrieves the key by provider ID even after an endpoint edit. A loopback service can forward a request to a cloud model. | Bind stored keys to provider and origin (scheme, host and effective port). For a legacy key with uncertain origin, ask for it again. Display the immediate endpoint and any known cloud execution. Apply the same sharing policy to retries. [Ollama cloud models](https://docs.ollama.com/cloud) |
| Responsiveness | The UI capture handler calls acquisition and PNG encoding directly. Acquisition waits up to three seconds for a frame. The guidance prototype joins its worker on Stop. | Run the work off the UI thread, carry cancellation into each operation and ignore callbacks from retired runs. Check that Stop and a second question work during a delayed first request. [WebView2 threading](https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/threading-model) |
| Microphone gesture | The global shortcut starts voice. An early release or unreadable key state can latch recording. Windows documents cases where a key-state query returns zero on failure. | Retain the current voice binding for existing profiles. Give typing its own panel control. Test selectable hold and toggle modes. In hold mode an uncertain release must end recording. [Windows key-state API](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getasynckeystate) |

**Voice evidence.** The working-tree speech path tries a configured neural server, a discovered Piper executable and voice, then Windows speech. The setup helper pins the 2023 Piper engine release but fetches the Amy model from a moving branch. Its current model card specifies Piper 1.5 or higher. Verify and pin a compatible pair before recommending the helper. The default profile and workspace build folders inspected here had no Piper voice installation. Actual playback engine, pronunciation, latency and owner preference remain unverified. [Pinned Piper release](https://github.com/rhasspy/piper/releases/tag/2023.11.14-2) · [Amy model card](https://huggingface.co/rhasspy/piper-voices/blob/main/en/en_US/amy/medium/MODEL_CARD)

**Verification scope.** The existing Debug test executable passed 19 selected cases and 72 assertions for push-to-talk, speech, guidance and capture policy. The existing Release executable passed 10 cases and 44 assertions and contained no guidance-loop cases. These runs used existing binaries. They did not exercise the real microphone, play a model voice or establish live pointing accuracy.

## M0 planning and audit

- [x] **M0 — Plan, environment audit, verification** (approved with changes, 2026-11-14)

   - [x] Dev environment audit

   - [x] Docs verification for the APIs and servers PROJECT.md names

   - [x] Repo layout and dependency list proposed

   - [x] Risks ranked, architecture challenges raised

   - [x] Owner approval

## M1 report (2026-11-15) — built, awaiting owner check

Build: `scripts\build.cmd` (debug) or `scripts\build.cmd release`. In CLion, open the folder and pick the `msvc-debug` preset. The front-end has no build step. Run `build\msvc-debug\buddy.exe`.

What exists:

- Win32 host (`src/app`) with WebView2 (`src/webhost`), per-monitor-v2 DPI manifest, minimum window size.

- Web UI in plain HTML/CSS/JavaScript modules (`ui/`), copied next to the exe and served from `https://app.buddy.example/` by virtual host mapping. No framework.

- Vendored at pinned versions, checksums verified against the npm registry: marked 18.2.0 (MIT), DOMPurify 3.4.18 (MPL-2.0 or Apache-2.0).

- CSP: `default-src 'none'`, scripts/styles/images/fonts from the bundled origin only, `connect-src 'none'`, Trusted Types required.

- Bridge protocol v1 (`src/core/protocol.*`, `ui/js/protocol.js`): envelope `{v, type, payload}`, strict validation on both sides.

- Themes: 14 UI tokens + 3 overlay tokens, JSON files in `themes/` (light, dark) plus `%LOCALAPPDATA%\Buddy\themes`. No colour literals in the CSS.

- Provider interface `IChatProvider::chat(messages, images, tools, options, sink, stop)` and one OpenAI-compatible client (D10) with entries for Anthropic and OpenAI.

- WinHTTP transport (D16): streaming reads, cancel, automatic proxy detection, TLS validation left on, redirects refused.

- API keys in Windows Credential Manager as `Buddy/apikey/<provider>`; settings in `%LOCALAPPDATA%\Buddy\settings.json` hold no secrets.

- `buddy_mock_server.exe`: a loopback OpenAI-compatible server for manual testing (`--port`, `--key`).

- Debug builds only: `BUDDY_PROFILE=<name>` isolates data and credentials; `BUDDY_UI_DIR` points at another UI folder.

Tested (ran on the test machine):

- 94 Catch2 test cases, 781 assertions, pass in debug and release. They cover the provider against a mock backend, the WinHTTP transport against a local mock HTTP server (streaming arrives incrementally, cancel aborts a stalled stream, redirects not followed, header injection refused), protocol validation, theme loading and validation, settings, URL rules, the real Credential Manager, and the controller.

- The running app against the mock server, driven through UI Automation with screenshots: start-up, settings page, key saved to Credential Manager, wrong key (401), streamed Markdown reply with code block and table, model name shown, Stop button, Escape, Enter to send, server error, cut-off stream, length-limited reply, new chat, theme switch at runtime (persists across restart), resize down to the minimum size, Alt+F4 from inside the web content, clean exit with no WebView2 processes left.

- Hostile model output (script, img, iframe, style, form, svg, javascript: links): shown as inert text; nothing executed or loaded.

- D17 lock-down, with a test page that has no CSP: fetch, image, WebSocket, iframe and top-level navigation to other origins blocked (the mock server received none); `window.open` blocked; microphone, geolocation and clipboard-read denied.

- A sandboxed `srcdoc` iframe (the M6 shape) loads, and its `chrome.webview.postMessage` call does not reach the host.

Not tested:

- A real call to Anthropic or OpenAI. No API key was available. Anthropic's endpoint, model id and field support were checked against its "OpenAI SDK compatibility" docs only.

- DPI change while running (one monitor at one scale: 125%). The handler follows the documented pattern but has not been exercised.

- Proxy detection and TLS failure paths (no proxy and no bad-certificate host to test against).

- DevTools and the default context menu being off in release builds: set in code, not confirmed by a test.

- Whether the caret is in the message box at start-up. Windows focus is inside the web content; automation readings on the text box were mixed.

- Typing through an input method (IME), screen readers, touch.

Problems found:

- Anthropic describes its OpenAI-compatible endpoint as intended for testing and comparison, not production. Through it there is no prompt caching, `strict` on tools is ignored, system messages are merged into one, and thinking is not returned. A native Anthropic adapter is planned after M2 (D10).

- The OpenAI entry ships with no default model: OpenAI's current model list was not verified, so the user must type one.

- The navigation guard first blocked `srcdoc` frames, which M6 needs. Fixed: frames may load `about:srcdoc` and `about:blank`.

- At widths under about 760 px the settings panel squeezed the chat. Fixed: it now covers the chat at narrow widths.

- WebView2 turns off its accessibility tree while the window is minimised. Expected, noted for M5a.

- Default toolset 14.51 (D7): no problems.

## M1.5 report (2026-11-15) — built, awaiting owner check

Buddy now lives in the notification area and is summoned by a hotkey. No model features were added; the panel reuses the M1 web UI and provider layer.

What exists:

- **Tray icon** with Open Buddy, Settings, Mute and Quit. Left click opens the main window. The icon is re-added if Explorer restarts.

- **Single instance.** A second launch asks the running Buddy to show its main window, then exits.

- **Start hidden.** Only the first run (no settings file yet) opens the main window. A start-up with no working hotkey also opens it, on the settings page.

- **Closing the main window hides it.** Quit is in the tray menu.

- **Global hotkey**, default `Alt+Shift+Space`, changed in Settings. It is not used by the default keymaps of Rider, PyCharm or CLion on this machine, nor by Windows.

- **Floating panel** (`src/app/panel_window.*`): frameless, always on top, no taskbar button, rounded by Windows 11. It opens next to the cursor on the monitor under it. It loads the same page with `?view=panel`, which switches the stylesheet to a compact layout.

- **Placement** is a pure function (`src/core/placement.*`): cursor + monitors + work areas + panel size -> rectangle.

- **Historical M1.5 behavior, superseded by the drawing canvas.** Host messages go to both windows, and a window that loads gets the conversation so far (`chat.history`).

- **Mute** is stored and shown but silences nothing yet: spoken output arrives in M3.

Hotkey conflicts:

- A new shortcut is registered before the old one is released, so a failed change never costs the working hotkey.

- When the shortcut belongs to another app, Buddy says so in three places: a tray notification, a banner in the main window, and the status line under the field in Settings.

- Refused with a reason: no Ctrl or Alt, the Windows key, F12, and combinations Windows owns.

Focus, and what Windows allows:

- Windows lets a process take the foreground only in certain cases, such as just after it received a hotkey or a click.

- Buddy first calls `SetForegroundWindow`. If Windows refuses, it attaches its input queue to the foreground thread (`AttachThreadInput`) and asks again. The log records which path was used.

- Measured: when the hotkey message arrived while another app had the foreground and Buddy had no fresh input, the direct call was refused and the attach path worked. When a Buddy window already had the foreground, the direct call worked.

- After showing, the host moves focus into the web view and sends `ui.focus_input`, and the page focuses the message box. This also fixes the M1 caret issue, whose cause was that the page is hidden until its theme arrives and a hidden element cannot take focus.

- On hide, Buddy hands the foreground back to the window that had it, while the panel is still the foreground window (the moment Windows permits it).

- Click-away hiding does not restore focus: the user has already chosen where it goes.

Tested (ran on the test machine, touching only Buddy's own windows):

- 137 Catch2 test cases pass in debug and release. New: 17 for placement, 12 for hotkey parsing and conflict handling, 9 for the controller's shell behaviour, plus settings and protocol additions.

- First run opens the main window; second run starts with no window; a second launch shows the first and exits.

- Closing the main window hides it; Quit exits with no WebView2 processes left.

- Hotkey message with another app in the foreground: panel appears beside the cursor, inside the work area, not covering the cursor, with the caret in the input. Text typed without clicking landed in the input, Enter sent it, and the answer streamed.

- Esc hides the panel and the previous window is the foreground again. With Buddy's main window as the previous window, focus returned to exactly that window.

- Hotkey toggles; click-away hides; a pinned panel stays; the Hide button hides a pinned panel; click-away switched off keeps the panel.

- Esc while a reply streams hides the panel, the reply continues, and it is there on return.

- Size is remembered across hides (stored in DIPs); the minimum size is enforced.

- A real conflict: a second Buddy in another test profile got Windows error 1409 for the same shortcut and reported it.

- Changing the hotkey makes the old one dead and the new one live; invalid shortcuts are refused with their reason.

- Mute toggles and is saved; the tray menu opens.

- A question asked in the panel appears in the main window; a theme change reaches an open panel.

UNTESTED in M1.5:

- **A real key press.** Automation may only touch Buddy's windows, so the hotkey was delivered as a window message, not typed. That is the harder case for focus (no foreground right), but the real keystroke path has not been run by me.

- **Focus returning to another app's window by identity.** Observed only as "the foreground is again a window of another app".

- **Moving the panel by its header.** It relies on WebView2's `app-region: drag` support; dragging needs real mouse input.

- **Resizing by the panel's edges with the mouse.** Size memory was tested by resizing the window programmatically.

- **Multiple monitors and mixed DPI.** Covered by the placement unit tests only; the machine has one display at 125 %.

- **An elevated app in the foreground.** Windows restricts what a normal process may do to an elevated one; the attach path is expected to fail there and the direct path to work after a real key press.

- **Whether the tray notification is displayed.** It is sent; Windows may suppress it (Focus Assist).

- **Clicking the tray icon.**

- **Windows 10.** Rounded corners are a Windows 11 feature.

Spike (report only, code in `spikes/transparent_webview`, built with `-DBUDDY_BUILD_SPIKES=ON`):

- **Rounded corners and a transparent background: yes**, with WebView2 "visual hosting": the web view renders into a DirectComposition visual in a window created with `WS_EX_NOREDIRECTIONBITMAP`, and its default background colour is set to alpha 0. Measured by reading pixels back over a magenta backdrop: transparent page areas showed the backdrop, including the cut-off outside a CSS `border-radius`, and the card showed its own colour.

- **Click-through and no focus: yes**, with `WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE`. Rendering continued with those styles.

- **A small visual following the mouse: feasible.** Moving that window once per display refresh gave 165 moves per second (the panel's refresh rate), longest gap 6.9 ms, at about 5 % of one core for the host process. WebView2's own processes were not measured, and the real cursor was not tracked.

- **Cost of that route:** in visual hosting the host must forward mouse and other input itself, so it suits a display-only overlay better than an interactive panel.

- **Not tried:** transparency in the ordinary windowed hosting the panel uses today. The panel gets its rounded corners from Windows 11 instead.

- **For M4:** the PROJECT.md plan (a Direct2D layered window for the overlay) stands. This spike shows a web-rendered overlay is a workable alternative if M4 wants HTML/CSS visuals.

Problems found:

- Hiding a pinned or click-away-disabled panel is only by Esc, the Hide button or the hotkey; that is by design but worth knowing.

- The panel and the main window each run a WebView2 renderer. The main window's is created on first open and kept afterwards.

- WebView2 turns off its accessibility tree while a window is hidden or minimised (seen in M1 too).

- `BUDDY_PROFILE` (debug builds) now also scopes the single-instance check and the host window class.

## M2 report (2026-11-15) — built, awaiting owner check

What exists:

- An explicit `Local server` provider using the existing WinHTTP transport and OpenAI-compatible provider. The user selects it, enters a localhost URL (default `http://127.0.0.1:9931/v1` ) and model name, then saves it.

- The local provider does not require an API key. Remote hosts are rejected by the existing URL/privacy rules, so a Local server cannot silently become a remote endpoint.

- A `Test vision` control sends a tiny image through the shared provider and reports whether the selected model accepts image input.

- The connector library also contains documented model-list/capability probes for llama-server, Ollama and LM Studio, but the normal UI no longer auto-discovers models; the user explicitly supplies the endpoint and model.

- Discovery and image-test work run on the worker thread, share the existing cancellation and timeout behavior, and surface server-not-running, authentication, malformed-list and timeout errors.

Tested:

- Debug and release builds and full Catch2 suite: 141 tests, 0 failures in each configuration.

- Connector unit tests cover llama-server-shaped model metadata, loopback rejection, and image transmission through the shared provider. Settings tests cover the explicit Local server provider.

- Existing provider tests continue to cover streaming, cancellation, dropped streams, empty replies, HTTP errors and slow/cold-start-friendly timeouts.

Not tested:

- A real llama-server process with Gemma 4 12B and its projector, because the model/projector paths were not supplied in this session.

- Manual Local server settings, streaming from the local model, stopping llama-server mid-answer, and the real image capability test.

- Ollama and LM Studio processes (their paths are implemented from the verified documentation but remain untested per D8).

## M2b report (2026-11-15) — built, awaiting owner check

What exists:

- Anthropic now uses a native Messages API adapter instead of the test-only OpenAI-compatible endpoint.

- Native requests send `POST /messages` with `x-api-key`, `anthropic-version: 2023-06-01`, top-level system prompts, native image blocks, tools, streaming events, cancellation, usage, and structured error mapping.

- OpenAI, Local server, and other compatible endpoints continue using the OpenAI-compatible provider.

- Anthropic adapter tests cover request shape, headers, image input, streaming, malformed streams, cancellation, and error responses. Controller fixtures cover native streaming and conversation history.

Tested:

- Debug and release builds and full Catch2 suite: 144 tests, 0 failures in each configuration.

Not tested:

- A real Anthropic request, invalid live key, rate-limit/overload response, or manual Stop action against the service.

- Current cloud model lists were not hardcoded; the existing editable model setting remains in use.

## M3 voice spike (2026-11-15) — decision recorded

- `Windows.Media.SpeechRecognition` is **not usable** in the current unpackaged
Win32 executable: Microsoft's current documentation requires MSIX package
identity. Packaging Buddy solely to obtain this API would be a larger
distribution change and is not justified for M3.

- WASAPI is suitable for explicit microphone capture while push-to-talk is
active. Windows SAPI `ISpVoice` is suitable for offline built-in text-to-speech
without bundling a model.

- M3 uses a swappable local OpenAI-compatible transcription adapter for
`/v1/audio/transcriptions`; it is loopback-only and sends bounded multipart WAV
payloads. No cloud STT adapter is planned for this first backend.

## M3 implementation progress (2026-11-15)

- Added bounded PCM16 WAV encoding in `src/core/wav.*`.

- Added strict local transcription in `src/providers/transcription.*`, including
loopback enforcement, multipart upload, bounded response parsing and transport
error reporting.

- Added a bounded WASAPI microphone recorder in `src/platform/wasapi_recorder.*`
with explicit device/format/start errors and a 30-second cap.

- Added `VoiceSession`, voice endpoint/model settings, `voice.state` protocol
messages, and UI controls for the local transcription URL/model.

- Added offline SAPI `ISpVoice` output with asynchronous playback, cancellation,
2,000-byte speech bounds, and mute enforcement for completed chat replies.

- Added persisted speech-output settings for installed Windows voice name,
speaking rate, and pitch; blank voice uses the system default.

- Hardened speech shutdown: tray quit now purges active SAPI audio before
controller/window teardown, without holding the state mutex during COM
cancellation, and joins the speech worker deterministically.

- Added an always-available tray **Cancel voice** action that cancels active
microphone recording, aborts an in-flight local transcription request, and
stops speech output.

- Added the same always-visible **Cancel voice** control to the main window
and floating panel UI through the `voice.cancel` protocol command.

- Changed SAPI playback to asynchronous speech with worker-side completion
waiting, so tray quit and cancellation can purge audio without blocking the
host window's message loop in synchronous `Speak`.

- Added an optional free local neural TTS backend using an OpenAI-compatible
loopback `/v1/audio/speech` endpoint returning WAV audio. Windows SAPI
remains the fallback when the local backend is unavailable or unconfigured.

- `Alt+Shift+Space` now controls voice and shows the compact chat/transcript panel;
the drawing overlay remains independent.

- Debug build and full Catch2 suite pass: 163 tests, 0 failures.

- The native hotkey now uses `GetAsyncKeyState` release polling at 16 ms intervals,
and the Buddy overlay indicator is enabled only while recording.

- Remaining: speak overlay captions, provide a toggle fallback, and perform
microphone/STT/manual checks.

Several entries above are superseded by the review below.

## M3 review and fixes (2026-11-16)

A review of the M3 code found defects that the 163 passing tests did not cover: nothing tested
the voice session, the speech output, the new settings or the new protocol messages. Fixed:

Voice input

- **The UI could freeze.** Pressing the shortcut during a transcription joined the worker on
the UI thread, for up to the 180 s HTTP idle timeout. `VoiceSession::start()` now returns at
once while a recording or transcription is running.

- **Quitting while recording uploaded the recording.** The destructor called `stop()`, which
starts a transcription, and then waited for it. It now cancels: the recording is dropped.

- **Microphone errors were lost.** The device is opened on the capture thread, so "no
microphone" surfaced as "No microphone audio was recorded." The recorder's own reason is now
reported, including a specific message when Windows privacy settings block the microphone.

- **A capture failure did not end the recording.** After an unplugged microphone the loop kept
polling until the 30 s limit. Any capture failure now ends it.

- **Microphone arrays with more than two channels were refused.** The mixer handles any
channel count; up to 16 are now accepted.

- The recorder took its mutex once per sample (48,000 times a second); now once per packet.

- **A quick tap recorded 16 ms and then failed**, and so did every press with an elevated
window in the foreground (`GetAsyncKeyState` reads all keys as up there). The toggle fallback
now exists: a release within 350 ms keeps recording until the next press
(`src/core/push_to_talk.h`, pure logic, unit-tested).

- Recordings shorter than 250 ms are not sent. Speech models invent text for near-empty audio.

- **A spoken question that could not be sent vanished.** With a reply still running, no model
chosen or no API key, the `chat.error` carried a request id no window had sent, so no window
showed it. The reason now goes out as a `voice.state` error.

- The release-polling timer kept firing at 16 ms forever after a cancel. It now stops.

- Transcribed text is trimmed (Whisper servers prefix a space) and blank text is "no speech".

- `VoiceSession` depended on the concrete WASAPI recorder and built its own HTTP transcriber.
It now takes `IAudioRecorder` (`src/core/audio_recorder.h`) and `ISpeechToText`
(`src/providers/transcription.h`), which is the swappable STT interface the milestone asks
for and what makes the session testable.

Speech output

- **Reply text was posted to ****`127.0.0.1:8000`**** by default.** The neural TTS URL and model had
defaults and could not be cleared, so every spoken reply was first sent to whatever listens
on port 8000, and Windows speech started about 2 s late when nothing does. The neural server
is now off by default and optional (empty URL), per PROJECT.md "Windows built-in voices first".

- **The pitch setting did nothing.** `<prosody pitch="N%">` is SSML, which SAPI ignores in this
mode: rendered to a memory stream, the audio was byte-identical to no pitch. It now uses
SAPI's `<pitch absmiddle="N">`, verified the same way to change the audio.

- **The voice setting did nothing.** The name was read from the token's root key; it is stored
under `Attributes`. Voices are now matched by short name or full description, case-insensitive
(verified against Zira and Hazel on this machine).

- **Replies starting with ****`<`**** were parsed as markup** and partly swallowed. Plain text is now
spoken with `SPF_IS_NOT_XML`.

- **A use-after-free race.** `purge()` used the `ISpVoice` pointer from the UI thread while the
worker could release it, and called a COM object created in another thread's apartment. The
worker now owns the voice alone and polls a stop token.

- **"Stop" did not stop a neural clip.** `PlaySound(NULL)` from another thread does not
interrupt a synchronous `PlaySound`; measured here, stop waited the full 5 s of a 5 s clip
with the UI thread blocked. Clips now play asynchronously and the worker ends them.

- Mute did not silence a neural clip or its download. It now stops everything.

- The neural reply was unbounded and unchecked. It is capped at 32 MB and must parse as WAVE
(`wav::duration_ms`); otherwise a Windows voice takes over, with a log line saying why.

- Text was cut at 2,000 bytes even mid-character; it is now cut on a UTF-8 boundary.

- Starting a recording stops speech, so Buddy does not talk over or record itself.

Settings, protocol, UI

- An empty voice model in `settings.json` was accepted (`json::empty()` is false for strings).

- The "Listening…" banner disappeared after 9 s while still recording, and "Transcribing…"
stayed after the round ended. Both now track the real state.

- State updates overwrote the voice and speech fields while the user was typing in them.

- UI text said the shortcut "shows and hides the panel" and hard-coded `Alt+Shift+Space`.

- Dead code removed: `Deps::configure_speech` (never set), the `speak("")` stop signal, the
duplicated settings sync after every UI message, the unused `avrt` link.

Tested:

- 203 Catch2 test cases pass in debug (was 163). New: 10 for the voice session against a fake
microphone and fake STT, 5 for push-to-talk, 8 for the controller's voice flow, 3 for speech
output, 3 for WAV duration, plus transcription, protocol and settings additions.

- By hand, silently: `buddy_tests "[.speech-device]"` plays a clip of silence through the real
audio device and checks that stop cuts it short. Pitch markup and voice lookup were checked
against the installed SAPI voices without playing sound.

UNTESTED in M3 (all need the owner; see TESTING.md):

- A real microphone recording. No audio was recorded during this review.

- A real transcription server and a real neural speech server. Only fakes were used. The
speech request sends `model`, `input` and `response_format` but no `voice`; a server that
requires `voice` will answer with an error and Buddy will fall back to a Windows voice.

- The shortcut as a real key press: hold, tap, and with an elevated window in the foreground.

- What a Windows voice sounds like for real replies. Markdown is stripped to plain text before
speech; a fenced-code reply is summarised as "The reply is in the chat panel." How that sounds
has not been heard.

- Whether `<pitch>` affects the newer OneCore voices.

## M3 captions (2026-11-18)

The remaining M3 code slice, split and implemented:

- Overlay captions are spoken unless Mute is on (`overlay.debug` captions and short chat replies).

- A short plain-text reply is also drawn on the overlay. Fenced code and tables stay in the panel.

- Speech uses the same plain-text conversion, so `**File**` is read as "File".

- The listening banner distinguishes hold-to-talk from the tap/toggle fallback
(`voice.state` `listening_toggle` after `PushToTalk::Latch`).

- New tests: `tests/test_caption.cpp`, controller caption/speech cases, push-to-talk Latch.

Remaining for M3: the owner checks listed under UNTESTED in M3. The M4 captions-first setting
(hide the panel, expand-back) is still M4.

## M3 verification follow-up (2026-11-18)

- Built the application and test targets in Debug and Release with
`scripts\build.cmd <config> notest`, reusing the already-installed dependencies. vcpkg's
pinned CMake download failed TLS in this environment, so manifest installation was disabled
only in the ignored `build\msvc-*` CMake caches; project dependency manifests were not changed.

- The full Catch2 suite excluding only `[winhttp]` passes in both configurations:
`buddy_tests.exe "~[winhttp]" --reporter compact` — 203 test cases and 7,478 assertions
per configuration. M3-focused tags `[voice],[transcription],[caption],[speech],[wav]` pass
54 cases and 338 assertions per configuration (included in the 203 above).

- Fixed the scripted Anthropic/OpenAI reply fixtures to encode multiline text as valid JSON.
The earlier code-reply speech assertion was caused by malformed mock SSE; the pre-escaped
Unicode fixture contract remains covered and passes.

- UNTESTED: the `[winhttp]` loopback integration group did not complete in this environment;
initial local mock connections failed and the full run stalled. No real microphone recording
or live STT/TTS request was made; the remaining owner checks below stay open.

## M4 progress (2026-11-15) — in progress

The platform-independent drawing-command boundary is now implemented in
`src/core/overlay_commands.*`. It accepts only the five planned command types
(`arrow`, `circle`, `highlight`, `label`, and `pulse`), enforces finite bounded
coordinates and sizes, limits command count and label length, rejects unknown
fields/types, and rejects unsafe label control characters.

The validator has unit coverage. A native `OverlayWindow` now creates a
topmost, tool, non-activating, click-through Win32 window, applies
`WDA_EXCLUDEFROMCAPTURE`, and renders the validated line/ellipse/rectangle
commands through Direct2D. It remains hidden until commands are supplied.
The full Debug suite passes with 158 tests.

Windows Graphics Capture frame acquisition is now implemented in
`src/platform/screen_capture.*`. It creates a D3D11 device, captures one
explicit window or monitor frame through Windows Graphics Capture, copies it
to a CPU-readable staging texture, and bounds the returned BGRA8 frame by the
requested maximum dimension. Invalid targets and size limits are covered by
unit tests.

Capture exclusion enforcement is now applied before frame acquisition, and
`capture.request` returns a PNG preview with dimensions and base64 data after
the target passes the privacy checks. Remote endpoints require the request's
preview flag when the persisted preview setting is enabled. The approved PNG
is now retained as a one-shot image and attached to the next chat request for
both native Anthropic and OpenAI-compatible providers; it is cleared when
that request starts so captures cannot leak into later turns. An editable capture-privacy section is now present in the main settings UI;
it persists bounded exclusion entries and the remote-preview requirement
through the strict host protocol. The overlay now has a 30 Hz animation timer,
animated pulse expansion, a mouse-following Buddy indicator, bounded
auto-fading captions, and a strict `overlay.debug` protocol surface with UI
controls for demo drawings, the indicator, captions, and clearing. The overlay
debug listeners now register during UI initialization, captions refresh their
cursor position before showing, and caption text uses the initialized
DirectWrite format. Caption placement was tightened to sit closer to the Buddy
indicator. The overlay render target now uses explicit 96-DPI drawing so the
mouse-following indicator remains aligned across the full display at scaled
DPI. Indicator updates now run at 16 ms intervals with a short easing step to
avoid visible pixel jumps while following the cursor, while keeping trailing
distance low. The indicator is a stroked ring offset by 24 physical pixels
diagonally so it does not sit directly under the mouse pointer, with a small
500 ms blinking center dot. When a caption appears, the ring expands and
stretches into a capsule before rendering the text beside the dot; caption
lifetimes are calculated from text length and clamped to 4–8 seconds. Manual
checks passed for the independent overlay colors, several foreground apps,
fullscreen browser video, and high-DPI positioning/focus/CPU behavior. The
Settings panel now exposes independent ring, dot, and caption
color inputs, persisted separately from the window theme. Caption expiry
animates the capsule back into the ring instead of snapping.
The UI protocol validator now accepts the overlay state and color-save message,
so app state is no longer rejected at startup.

The persisted capture policy is now defined: capture remains explicit, the
default exclusion list covers common password-manager/security windows, and
remote image sends require a preview by default. Windows title/process
matching and the user-facing editor are implemented.

The bridge now has a strict `capture.request` boundary for explicit monitor or
window capture requests with a preview flag. The native capture service is now wired through request handling: target
resolution, exclusion matching, frame capture, PNG encoding, and
`capture.preview` delivery occur in that order. The encoded frame is attached
to the next chat request after the preview is delivered.

The privacy decision logic is now isolated in `core/capture_policy`: exclusion
matching is case-insensitive across process name and window title, and preview
is mandatory for non-loopback endpoints when enabled. Native `HWND` identity
collection is now implemented in `platform/capture_target.*`; it reads a
bounded window title and executable name using limited process-query rights
without changing or capturing the target. The capture implementation now
consumes these resolved targets without activating or modifying the target.

Target resolution now also occurs at request time: window capture resolves the
foreground top-level window, while monitor capture resolves the monitor and
its bounds containing that window. If either target cannot be resolved, an
explicit error is returned; the eventual capture path must still reject
Buddy-owned windows before creating a frame.

The target layer now rejects Buddy-owned main, panel, and overlay windows by
their registered Win32 class names before resolving a capture target.
The foreground resolver now refuses self-capture before returning either a
window or monitor target. Debug validation passes with 158 tests.

The final M4 implementation slice adds animated pulse rendering, a
mouse-following Buddy indicator, bounded auto-fading captions, and a strict
`overlay.debug` protocol/UI panel for exercising those features. DirectWrite
text formatting is used for captions and labels. Automated validation passes
with 158 tests; the remaining interactive M4 check is confirming that a saved
capture does not contain the overlay. Multi-monitor/mixed-DPI behavior remains
untested where no additional display was available.

Overlay diagnostics now log creation success, debug-command receipt and
dispatch, indicator enable/disable, cursor-position failures, and clearing.
The indicator is shown and positioned immediately when enabled, and cursor
coordinates are converted from screen space to the overlay's work-area
coordinates.

## M4 verification follow-up (2026-11-18)

The M4 implementation slice is complete; the milestone remains unchecked until the owner verifies
the saved-capture exclusion behavior. The capture flow is two-phase: an explicit screen/window
capture is shown in a review dialog, with its dimensions, provider, and canonical endpoint URL
shown before the user approves or discards it. Approval stages the PNG for only the next chat
request; removing it or changing the provider/endpoint clears it. Capture output is capped at a
1024-pixel maximum dimension to keep the preview bounded. The foreground handle is normalized to
the external top-level window for target identity and exclusion checks, including when capture is
requested from the floating panel.

Captions-first now hides the panel only for short eligible replies. Code, tables, and detected
Mermaid/SVG/ASCII diagrams stay in the panel; complex panel replies expose an expand action. The
setting can be turned off to keep replies in the panel. The pass also fixed a missing UTF-8/UTF-16
conversion include discovered by compilation and corrected an obsolete protocol test that still
treated the new `captions_first` field as malformed.

Verification on 2026-11-18: full Debug and Release app/test targets built from task-local
`.work` directories using the already-installed vcpkg dependencies. In each configuration,
`buddy_tests.exe "~[winhttp]" --reporter compact` passed **210 test cases and 7,535 assertions**.
This filter excludes the WinHTTP loopback integration group, which was not re-run in this pass;
the earlier M3 verification follow-up records the local mock-server issue. `git diff --check`
passed. JavaScript syntax could not be checked with Node because Node is not installed on this
machine; the edited bridge/UI code was reviewed but not runtime-tested here.

Still UNTESTED by the owner: save a capture over another app and verify the overlay is absent;
exercise mixed-DPI/multiple-monitor capture where available. Earlier manual checks for colors,
foreground apps, fullscreen browser video, and high-DPI positioning/focus/CPU behavior remain as
recorded above.

## Release preparation (2026-11-15)

- Secret scan of the working tree and the one commit in history: no real keys, tokens or credentials. The only matches are made-up test values such as `sk-test` and `mock-key`.

- Machine-specific details in this file and PROJECT.md were replaced with generic wording.

- Added `README.md`, `THIRD_PARTY_NOTICES.md` and `docs/screenshots/`.

- `.gitignore` rewritten; `.idea/` untracked and ignored.

- Still to do by the owner: add the MIT `LICENSE` file, and decide whether to rewrite the first commit (it carries the author's e-mail address and the four `.idea/` files).

- For binary releases (M10): ship `THIRD_PARTY_NOTICES.md` with the installer. The WebView2 loader (BSD-3-Clause) is linked into `buddy.exe`, and DOMPurify (Apache-2.0) ships in `ui/vendor/`.

## To verify before use

- D10 (checked 2026-11-15): Anthropic's OpenAI-compatible endpoint supports streaming, image input by URL or data URL, and tool calls. It rejects audio and file parts, ignores `strict`, and on current models rejects non-default `temperature`/`top_p` and forced tool choice. The client sends none of those. Still to do: one real call with a key.

- D10: an inline note left in this file on 2026-11-14 said "initially go with anthropic and local models". Recorded here as Anthropic and OpenAI in M1 and local models in M2, all through the one client.

## Dev environment (2026-11-14)

Test machine: one Windows 11 laptop (26H2, build 26300) with an AMD integrated GPU and an NVIDIA discrete GPU, 16 GB RAM, one display at 125 % scale.

| Item | State | Detail |
| --- | --- | --- |
| Git | OK | 2.45.1 (2.56 available) |
| MSVC | OK | Build Tools 2026; default toolset 14.51 (14.44 also installed) |
| CMake / Ninja | OK, not on PATH | CMake 4.3.1 with Build Tools; both bundled with CLion |
| vcpkg | OK | VS-bundled 2026-07-27, manifest mode only |
| Windows SDK | OK | 10.0.26100 and 10.0.22621; C++/WinRT, UIA, Direct2D, DirectComposition, WASAPI, WinHTTP, wincred headers present; inspect.exe and accevent.exe present |
| WebView2 Runtime | OK | 157.0.4341.46 |
| WebView2 SDK | Via vcpkg | 1.0.4314.35, fetched by the manifest at M1 |
| llama.cpp | OK | b12019 (Vulkan, on PATH) and b12024 (CUDA); default port 9931. This is the M2 test server |
| Ollama / LM Studio | Not installed | Not required (D8) |
| Installer tooling | Deferred | Inno Setup vs WiX decided at M10 (D9) |
| JDK / Gradle | Deferred | M5b (D9, D19) |
| Target apps | Present | Rider, PyCharm, CLion, Unreal Engine 5.8 and 5.9 |
| OCR / speech languages | One language (English) | 3 Windows voices |

## Verification log

Ran on this machine:

- Toolchain, SDK headers and tools exist; bundled vcpkg runs.

- UIA walk of the running CLion window: 2 elements. Unreal Editor: 4 elements. Default settings in both.

- `llama-server --help` on both builds: default port 9931.

- OCR, TTS and speech-recogniser language lists can be enumerated from an unpackaged process. Recognition itself was not run.

Checked against docs only:

- `WDA_EXCLUDEFROMCAPTURE`: Windows 10 2004+, top-level windows of the calling process.

- `GraphicsCaptureSession.IsBorderRequired`: build 20348+, so the capture border cannot be removed on Windows 10 22H2.

- `RegisterHotKey`: posts on key press; F12 and Win-key combinations are reserved.

- WebView2: virtual host mapping serves static files with no custom headers; top-level `WebMessageReceived` covers the top-level document only.

- Ollama: port 11434; `/api/show` returns `capabilities` and an architecture-prefixed context length.

- LM Studio: port 1234; `/api/v1/models` (0.4.0+) returns capabilities, `max_context_length` and loaded instances; `/api/v0/models` is the older form.

- llama-server: `/props` returns `modalities` and `n_ctx`; `/v1/models` returns `architecture.input_modalities`.

- JetBrains IDEs expose accessibility through Java Access Bridge plus an IDE setting, not UIA.

- Unreal exposes a Slate UIA provider only with `Accessibility.Enable 1`.

- Anthropic's native Messages API: `anthropic-version: 2026-10-21` rejects `temperature`, `top_p`, `top_k`; current models reject forced tool choice. Its OpenAI-compatible endpoint has not been checked.

- Licences: farzaa/clicky MIT, ClickyX MIT. ClickyWin not found. Official HeyClicky app licence not stated.

Guesswork, to be settled by running code:

- Whether an unpackaged app can turn off the capture border on Windows 11 (docs tie the consent call to a package-manifest capability).

- (Settled in M1: a sandboxed iframe without `allow-same-origin` cannot message the host.)

- Whether the WinRT speech recogniser works at all without package identity.

- How Ollama behaves on context overflow.

- Whether Java Access Bridge or the Unreal cvar give a tree good enough for element IDs.

- Whether `WDA_EXCLUDEFROMCAPTURE` holds for the overlay's final window style.

## Early voice design

## M3 voice interaction decision

- `Alt+Shift+Space` is reserved for push-to-talk voice interaction, not panel toggling.

- The compact floating panel is the chat/transcript surface for voice input and replies.

- The native drawing overlay remains a separate surface for Buddy indicators and drawing commands; it is not the chat window.

- The current implementation routes the hotkey to `VoiceSession`; release polling
stops capture when a shortcut key is released, and a quick tap keeps recording until the
next press (the toggle fallback). Caption speech and manual microphone/STT checks remain.

## Original implementation briefs

These are historical specifications for the first shell and providers. The [release roadmap](../planning/RELEASE_ROADMAP.md) supersedes their scheduling and scope.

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
