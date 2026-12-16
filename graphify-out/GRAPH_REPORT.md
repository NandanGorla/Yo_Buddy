# Graph Report - Yo_Buddy  (2026-12-16)

## Corpus Check
- 184 files · ~225,291 words
- Verdict: corpus is large enough that graph structure adds value.
- Unclassified: 12 file(s) not represented in the graph (top: (none) 8, .manifest 2, .cmake 1)

## Summary
- 3291 nodes · 5985 edges · 185 communities (163 shown, 22 thin omitted)
- Extraction: 95% EXTRACTED · 5% INFERRED · 0% AMBIGUOUS · INFERRED: 284 edges (avg confidence: 0.85)
- Token cost: 0 input · 0 output

## Graph Freshness
- Built from commit: `5bdbd5cf`
- Run `git rev-parse HEAD` and compare to check if the graph is stale.
- Run `graphify update .` after code changes (no API cost).

## Community Hubs (Navigation)
- protocol.cpp
- .on_message
- AppController
- test_app_controller.cpp
- theme.cpp
- catch_test_macros
- OverlayWindow
- Settings
- FakeRecorder
- apply_shape_action
- pointing_select.cpp
- algorithm
- WasapiRecorder
- MainWindow
- impl_
- marked.esm.js
- vector
- Deps
- Event
- test_guidance_loop.cpp
- test_openai_compat.cpp
- purify.es.js
- test_settings.cpp
- panel_window.cpp
- App
- .chat
- Harness
- main.js
- pointer_lesson.cpp
- caption.cpp
- Manager
- ChatOptions
- ChatView
- ManagedWhisper
- write
- protocol.js
- HttpHandlers
- transparent_webview/main.cpp
- WebViewHost
- .chat
- local_endpoint.cpp
- test_drawing_lesson.cpp
- .begin_chat
- Narrator
- TranscriptionResult
- UiDispatcher
- GroundedElement
- overlay_commands.cpp
- createDOMPurify
- encode_pcm16
- annotate_elements
- overlay_window.cpp
- drawing_lesson.cpp
- canvas-scene.js
- markdown.js
- PcmOutput
- PanelWindow
- Deps
- GuidanceLoop
- EventSink
- MockServer
- uia_grounder.cpp
- NamedGuide
- PushToTalk
- AnthropicConfig
- test_placement.cpp
- GuidanceStep
- panel.js
- .transcribe
- SseParser
- narrator/main.cpp
- test_voice_session.cpp
- .speak
- Rig
- Rect
- HttpResponse
- VoiceSession
- IAudioRecorder
- test_hotkey.cpp
- ChatResult
- test_guidance_step.cpp
- test_sse_parser.cpp
- mock_server/main.cpp
- IHttpTransport
- read_step
- LabelBox
- Status
- credential_store.cpp
- FakeTranscriber
- hotkey.cpp
- check_circle_relation.py
- string
- .point_at
- Circle
- place_panel
- WebViewConfig
- FakeTransport
- capture_policy.cpp
- test_caption.cpp
- Layout
- kokoro_download.cpp
- HttpRequest
- Player
- LocalTranscriber
- .paint
- IllustratedStep
- TargetResult
- Frame
- TraceTransport
- GroundedElement
- ChatStatus
- Restore
- EncodedFrameResult
- test_canvas_motion.mjs
- Svg
- placement.h
- link
- check_geometry.ps1
- DrawingStream
- FakeCredentials
- collect_pointing_candidates
- repeat_hint
- text.cpp
- bridge.js
- L
- Session
- capture_one
- .taskbar_controls
- wstring
- CancellableRequest
- Monitor
- Catalog
- HttpOutcome
- FakeRegistrar
- IRegistrar
- MemoryDiagram
- stringifyValue
- onError
- Walkthrough
- ChatMessage
- State
- Block
- test_canvas_shape.cpp
- Binding
- clone
- #e
- WinHotkeyRegistrar
- Input
- capture_target.cpp
- GdiplusScope
- CaptureState
- _slicedToArray
- P
- Result
- MonitorTarget
- test_push_to_talk.cpp
- ChatSink
- Arrow
- Backdrop
- Pulse
- theme.js
- control_name
- de
- vcpkg.json
- DpiScope
- element_grounding.cpp
- WindowIdentity
- Voice
- AppController::DeltaBuffer
- resume
- ProviderCase
- narrow
- widen
- Fixture
- State

## God Nodes (most connected - your core abstractions)
1. `AppController` - 132 edges
2. `OverlayWindow` - 87 edges
3. `App` - 82 edges
4. `Deps` - 58 edges
5. `PanelWindow` - 50 edges
6. `Settings` - 39 edges
7. `Harness` - 37 edges
8. `MainWindow` - 36 edges
9. `createDOMPurify()` - 33 edges
10. `impl_` - 33 edges

## Surprising Connections (you probably didn't know these)
- `Harness` --references--> `ViewId`  [EXTRACTED]
  tests/test_app_controller.cpp → src/app/app_controller.h
- `Harness` --references--> `AppController`  [EXTRACTED]
  tests/test_app_controller.cpp → src/app/app_controller.h
- `error_of()` --calls--> `parse_ui_message()`  [INFERRED]
  tests/test_protocol.cpp → src/core/protocol.cpp
- `expect()` --calls--> `parse_ui_message()`  [INFERRED]
  tests/test_protocol.cpp → src/core/protocol.cpp
- `FakeCredentials` --inherits--> `ICredentialStore`  [EXTRACTED]
  tests/test_app_controller.cpp → src/core/credentials.h

## Import Cycles
- None detected.

## Communities (185 total, 22 thin omitted)

### Community 0 - "protocol.cpp"
Cohesion: 0.07
Nodes (57): app_state(), bad_payload(), capture_cleared(), capture_preview(), capture_ready(), capture_used(), chat_cleared(), chat_delta() (+49 more)

### Community 1 - ".on_message"
Cohesion: 0.04
Nodes (77): AppReady, CaptureRequest, preview, target, CaptureResolve, action, capture_id, ChatCancel (+69 more)

### Community 2 - "AppController"
Cohesion: 0.03
Nodes (47): AppController, active_model_, active_pointing_, active_request_, active_voice_request_, alive_, allow_model_example_, busy_ (+39 more)

### Community 3 - "test_app_controller.cpp"
Cohesion: 0.03
Nodes (75): "a chat example advances its desktop drawing after real Kokoro playback", "a disconnected clock is repaired before the panel shows any geometry", "a hand-placed range uses one bounded sequence repair", "a new voice question lets generation finish but replaces older speech", "a repeated locator opening never falls back to chat", "an unsuccessful or cancelled drawing clears the previous model scene", "cancel voice stops pending routing and completed but undelivered speech", "controller: a chat streams started, deltas and done" (+67 more)

### Community 4 - "theme.cpp"
Cohesion: 0.05
Nodes (38): AppController::active_theme(), OverlayWindow::OverlayWindow(), builtin_theme(), fail(), is_digit(), is_valid_color(), is_valid_display_name(), is_valid_font_list() (+30 more)

### Community 5 - "catch_test_macros"
Cohesion: 0.04
Nodes (33): "activity revisions coalesce and cancellation wins", "permission stays visible under routine activity floods", "capture policy: exclusion matching covers process and title", "capture policy: remote sends require preview", "capture target: current process window identity is bounded", "capture target: foreground target resolution returns a usable target", "capture target: invalid handles are never treated as Buddy windows", "capture target: invalid window is rejected" (+25 more)

### Community 6 - "OverlayWindow"
Cohesion: 0.04
Nodes (35): OverlayWindow::update_animation_timer(), OverlayWindow, animation_timer_running_, backdrop_brush_, brush_, caption_, caption_collapse_until_, caption_color_ (+27 more)

### Community 7 - "Settings"
Cohesion: 0.06
Nodes (39): Settings::active(), defaults(), from_json(), load(), ProviderConfig, base_url, default_base_url, default_model (+31 more)

### Community 8 - "FakeRecorder"
Cohesion: 0.15
Nodes (8): FakeRecorder, can_start, failure, rate, recorded, start_error, starts, stops

### Community 9 - "apply_shape_action"
Cohesion: 0.08
Nodes (25): apply_shape_action(), bounded(), Bounds, bottom, left, bounds_of(), right, top (+17 more)

### Community 11 - "pointing_select.cpp"
Cohesion: 0.06
Nodes (39): build_intent_prompt(), build_prompt(), CandidateItem, id, label, location, type, classify_utterance() (+31 more)

### Community 12 - "algorithm"
Cohesion: 0.07
Nodes (12): VoiceSession::state(), Clock, "a missing bundled Heart can be repaired with its verified voice download", "a muted or interrupted Kokoro preview stays silent", "bundled Heart synthesizes a local WAV without a server or audio device", "Kokoro refuses a corrupt voice pack and never sends lesson text", "Kokoro starts real playback and mute interrupts it", "PCM16 WAV has a canonical header and samples" (+4 more)

### Community 13 - "WasapiRecorder"
Cohesion: 0.06
Nodes (18): WasapiRecorder::capture(), WasapiRecorder::error(), WasapiRecorder::ready(), WasapiRecorder::recording(), WasapiRecorder::sample_rate(), WasapiRecorder::start(), WasapiRecorder::stop(), WasapiRecorder::WasapiRecorder() (+10 more)

### Community 14 - "MainWindow"
Cohesion: 0.05
Nodes (25): MainWindow::apply_theme(), MainWindow::capture_target_window(), MainWindow::create(), MainWindow::create_webview(), MainWindow::destroy(), MainWindow::MainWindow(), MainWindow::visible(), MainWindow (+17 more)

### Community 15 - "impl_"
Cohesion: 0.10
Nodes (15): hr_text(), is_app_url(), is_external_fetch(), starts_with_ci(), impl_, closed, config, controller (+7 more)

### Community 16 - "marked.esm.js"
Cohesion: 0.06
Nodes (8): Ee(), fences(), ie(), inlineText(), list(), listitem(), qt(), vt()

### Community 17 - "vector"
Cohesion: 0.10
Nodes (13): "Anthropic errors expose safe API messages", "Anthropic request uses native Messages format", "Anthropic streaming yields text and usage", "GroundedElement: construct and collect", "GroundedElement: default construction", "grounding merges scaled crop coordinates without duplicating IDs", "grounding preserves a subpixel target and rejects invalid frame metadata", "GroundingResult: not ok when error set" (+5 more)

### Community 18 - "Deps"
Cohesion: 0.06
Nodes (31): Deps, app_version, cancel_voice, capture_foreground_window, capture_frame, clear_cloud_audio, credentials, draw_lesson (+23 more)

### Community 19 - "Event"
Cohesion: 0.07
Nodes (22): Event, cancelled, deadline, id, kind, percent, revision, Feed (+14 more)

### Community 20 - "test_guidance_loop.cpp"
Cohesion: 0.07
Nodes (24): "ElevenLabs account voices follow an encoded pagination token", "ElevenLabs starts the Windows audio device before HTTP ends and cancels or replays locally", "ElevenLabs streams PCM for the selected voice and rejects error bodies", "GuidanceLoop: a step cannot point to an unknown ID", "GuidanceLoop: bad JSON from model triggers error", "GuidanceLoop: cancelled observation cannot reappear after starting again", "GuidanceLoop: DONE sentinel triggers on_done", "GuidanceLoop: error when grounding fails" (+16 more)

### Community 21 - "test_openai_compat.cpp"
Cohesion: 0.07
Nodes (29): "a 200 that is not a chat reply is a bad response", "a completed stream with no text is reported as an empty reply", "a finish reason without the DONE marker is accepted", "a reply cut off by the length limit still succeeds", "a server that ignores streaming still yields the reply", "a stream that ends early is reported, not treated as complete", "a streamed reply is delivered piece by piece", "an empty stream is a bad response" (+21 more)

### Community 22 - "purify.es.js"
Cohesion: 0.06
Nodes (31): ARIA_ATTR, ATTR_VALUE_BREAKOUT, ATTR_WHITESPACE, COMMENT_MARKUP_PROBE, CUSTOM_ELEMENT, DATA_ATTR, DOCTYPE_NAME, ELEMENT_MARKUP_PROBE (+23 more)

### Community 23 - "test_settings.cpp"
Cohesion: 0.15
Nodes (12): "settings: a round trip keeps user choices", "settings: bad shell options fall back or are clamped", "settings: bad voice and speech options fall back or are clamped", "settings: capture policy defaults and round-trip", "settings: companion shell options round-trip", "settings: damaged input falls back field by field", "settings: defaults include cloud and explicit local providers", "settings: save and load through a file" (+4 more)

### Community 24 - "panel_window.cpp"
Cohesion: 0.11
Nodes (10): PanelWindow::apply_theme(), PanelWindow::capture_target_window(), PanelWindow::create(), PanelWindow::create_webview(), PanelWindow::destroy(), PanelWindow::toggle(), enumerate_monitors(), serialize_shapes() (+2 more)

### Community 25 - "App"
Cohesion: 0.06
Nodes (26): App, cloud_speech_, controller_, credentials_, dispatcher_, host_, icon_large_, icon_small_ (+18 more)

### Community 26 - ".chat"
Cohesion: 0.12
Nodes (10): build_chat_request(), default_message(), extract_error_message(), starts_with(), status_from_http(), StreamDecoder, input_tokens_, output_tokens_ (+2 more)

### Community 27 - "Harness"
Cohesion: 0.09
Nodes (13): Harness, captions, controller, credentials, dir, hidden, mutex, opened_main (+5 more)

### Community 28 - "main.js"
Cohesion: 0.09
Nodes (23): applyHotkey(), autosizeInput(), cancelReply(), chat, el, elevenAccount, focusInput(), insertExample() (+15 more)

### Community 29 - "pointer_lesson.cpp"
Cohesion: 0.11
Nodes (23): Cell, name, value, code_in(), digit(), draw_pointer(), letter(), lower_words() (+15 more)

### Community 30 - "caption.cpp"
Cohesion: 0.33
Nodes (15): append_collapsed(), find_emphasis_close(), for_overlay(), for_speech(), has_diagram(), has_fenced_code(), has_table(), is_space() (+7 more)

### Community 31 - "Manager"
Cohesion: 0.17
Nodes (7): AppController::apply_stored_hotkey(), AppController::hotkey_binding(), AppController::release_hotkey(), Manager, ParseResult, binding, error

### Community 32 - "ChatOptions"
Cohesion: 0.14
Nodes (12): build_anthropic_request(), ChatOptions, max_output_tokens, model, response_schema, ImageInput, base64, media_type (+4 more)

### Community 34 - "ManagedWhisper"
Cohesion: 0.10
Nodes (15): ManagedWhisper::installed(), ManagedWhisper::prepare(), ManagedWhisper::start_locked(), ManagedWhisper::stop_locked(), loopback_port(), ManagedWhisper, external_, folder_ (+7 more)

### Community 35 - "write"
Cohesion: 0.10
Nodes (13): error(), info(), init(), Level, Error, Info, level_name(), Warn (+5 more)

### Community 36 - "protocol.js"
Cohesion: 0.14
Nodes (26): encoder, hasExactly(), INCOMING, isBool(), isCanvasScene(), isCanvasShape(), isColor(), isElevenVoice() (+18 more)

### Community 37 - "HttpHandlers"
Cohesion: 0.15
Nodes (6): HttpHandlers, on_chunk, on_head, Pages, urls, collect()

### Community 38 - "transparent_webview/main.cpp"
Cohesion: 0.11
Nodes (8): describe_pixel(), on_controller(), process_cpu_seconds(), report(), run_measurements(), screen_pixel(), window_proc(), wWinMain()

### Community 39 - "WebViewHost"
Cohesion: 0.11
Nodes (9): PanelWindow::layout_webview(), WebViewHost::close(), WebViewHost::focus(), WebViewHost::notify_parent_moved(), WebViewHost::ready(), WebViewHost::WebViewHost(), WebViewHost, kHostName (+1 more)

### Community 40 - ".chat"
Cohesion: 0.14
Nodes (6): Decoder, input_tokens_, output_tokens_, stop_reason_, tools_, error_message()

### Community 41 - "local_endpoint.cpp"
Cohesion: 0.05
Nodes (47): all_digits(), BaseUrl, host, https, path, port, BaseUrlResult, error (+39 more)

### Community 42 - "test_drawing_lesson.cpp"
Cohesion: 0.05
Nodes (36): "a cycle connects its last and first stages while a flow stays open", "a focused ordered range cannot contradict its directional caption", "a model can describe arbitrary 2D diagrams and rotate general 3D geometry", "a small mesh uses a stable scale through a complete turn", "a streamed plan stays separate from Markdown, including at every possible split", "a two-hand dial shares a pivot and supports fractional readings", "binary-search sequence includes every remaining value without overlapping labels", "general layout commands use the supplied measurements, stages and plot samples" (+28 more)

### Community 43 - ".begin_chat"
Cohesion: 0.15
Nodes (13): actionable_control(), AppController::hotkey_active(), AppController::hotkey_message(), AppController::invalidate_cloud_account(), AppController::lesson_state(), AppController::pause_lesson(), AppController::run_named_guidance_step(), AppController::send_history() (+5 more)

### Community 44 - "Narrator"
Cohesion: 0.09
Nodes (14): Narrator::prepare(), Narrator::stop(), Session, Narrator, bundle_, library_, muted_, prepared_pcm_ (+6 more)

### Community 45 - "TranscriptionResult"
Cohesion: 0.14
Nodes (5): owns_listener(), unavailable(), build_transcription_multipart(), fail(), transport_error()

### Community 46 - "UiDispatcher"
Cohesion: 0.10
Nodes (9): bring_to_foreground(), color_from_hex(), UiDispatcher::drain(), create_app_icon(), scale_for(), UiDispatcher, hwnd_, mutex_ (+1 more)

### Community 47 - "GroundedElement"
Cohesion: 0.14
Nodes (9): GroundingResult, annotated_png_b64, elements, error, IElementGrounder, OcrGrounder, MockGrounder, result_to_return (+1 more)

### Community 48 - "overlay_commands.cpp"
Cohesion: 0.25
Nodes (7): coordinate(), exact_keys(), extent(), fail(), number(), parse_commands(), safe_label()

### Community 49 - "createDOMPurify"
Cohesion: 0.10
Nodes (22): arrayForEach, arrayLastIndexOf, arrayPop, arrayPush, arraySlice, arraySplice, createDOMPurify(), _executeHooks() (+14 more)

### Community 50 - "encode_pcm16"
Cohesion: 0.12
Nodes (7): duration_ms(), encode_pcm16(), fail(), put_u16(), put_u32(), set_u32(), two_seconds()

### Community 51 - "annotate_elements"
Cohesion: 0.11
Nodes (14): annotate_elements(), AnnotatorConfig, border_width_px, draw_border, fill_alpha, fill_rect, label_font_size, b64_encode() (+6 more)

### Community 52 - "overlay_window.cpp"
Cohesion: 0.13
Nodes (7): OverlayWindow::create_device(), OverlayWindow::destroy(), OverlayWindow::discard_target(), OverlayWindow::has_pulsing_commands(), OverlayWindow::invalidate_indicator(), OverlayWindow::smooth_indicator(), visible_color()

### Community 53 - "drawing_lesson.cpp"
Cohesion: 0.25
Nodes (18): asks_to_draw(), contains_non_negated_term(), drawing_schema(), focused_range_items(), is_marker_named_in(), is_negated_before(), is_word_char(), mentions() (+10 more)

### Community 54 - "canvas-scene.js"
Cohesion: 0.24
Nodes (10): attributes, canvasSceneRenderer(), advance(), createShape(), endpoints, fitScene(), position, rectangle (+2 more)

### Community 55 - "markdown.js"
Cohesion: 0.21
Nodes (10): ALLOWED_ATTR, ALLOWED_TAGS, escapeHtml(), html(), HTML_ESCAPES, image(), link(), markdown (+2 more)

### Community 56 - "PcmOutput"
Cohesion: 0.11
Nodes (8): PcmOutput, blocks_, device_, pending_, queued_blocks_, sample_rate_, started_, stop_

### Community 57 - "PanelWindow"
Cohesion: 0.06
Nodes (16): PanelWindow, applied_theme_, background_, background_brush_, drawing_, hiding_, Options, hide_on_click_away (+8 more)

### Community 58 - "Deps"
Cohesion: 0.13
Nodes (8): GuidanceLoop::launch_observation(), Deps, callbacks, capture_and_ground, grounder, run_on_ui, send_to_model, IGuidanceCallbacks

### Community 59 - "GuidanceLoop"
Cohesion: 0.11
Nodes (10): GuidanceLoop::GuidanceLoop(), GuidanceLoop::next(), GuidanceLoop::running(), GuidanceLoop::stop(), GuidanceLoop, alive_, goal_, hwnd_ (+2 more)

### Community 60 - "EventSink"
Cohesion: 0.12
Nodes (12): StepEvent, annotated_png_b64, element_h, element_w, element_x, element_y, step, step_number (+4 more)

### Community 61 - "MockServer"
Cohesion: 0.12
Nodes (10): MockServer, port, server, thread, ms_between(), Received, body, chunk_times (+2 more)

### Community 62 - "uia_grounder.cpp"
Cohesion: 0.22
Nodes (3): narrow(), UiaGrounder, automation_

### Community 63 - "NamedGuide"
Cohesion: 0.10
Nodes (16): CaptureConsent, approved, id, image, ChatRefusal, code, message, NamedGuide (+8 more)

### Community 64 - "PushToTalk"
Cohesion: 0.14
Nodes (12): PushToTalk, Action, Latch, None, Start, Stop, kTapMs, Mode (+4 more)

### Community 65 - "AnthropicConfig"
Cohesion: 0.11
Nodes (16): AnthropicConfig, api_key, api_version, base_url, AnthropicProvider, AnthropicProvider::AnthropicProvider(), config_, IHttpTransport (+8 more)

### Community 66 - "test_placement.cpp"
Cohesion: 0.11
Nodes (17): "placement: a cursor outside every monitor uses the nearest one", "placement: a margin is kept from the work-area edges", "placement: a monitor reporting a zero DPI is treated as 100 %", "placement: a panel larger than the work area is shrunk to fit", "placement: a taskbar on the left or top is respected", "placement: a tiny work area still yields a rectangle inside it", "placement: DIP conversion rounds and round-trips", "placement: in the bottom-right corner it flips both ways" (+9 more)

### Community 67 - "GuidanceStep"
Cohesion: 0.18
Nodes (9): GuidanceStep, element_id, expect, highlight, instruction, why, parse_step(), require_int() (+1 more)

### Community 68 - "panel.js"
Cohesion: 0.15
Nodes (10): axisSelection, byId(), canvas, controls, example, exampleError, ink, renderScene (+2 more)

### Community 69 - ".transcribe"
Cohesion: 0.16
Nodes (6): VoiceSession::VoiceSession(), has_audible_signal(), Callbacks, on_state, on_text, ISpeechToText

### Community 70 - "SseParser"
Cohesion: 0.15
Nodes (8): SseParser, data_, event_, first_line_, has_data_, kMaxEventBytes, line_, skip_lf_

### Community 71 - "narrator/main.cpp"
Cohesion: 0.13
Nodes (6): Output, bytes, failed, pcm16(), wmain(), write_wav()

### Community 72 - "test_voice_session.cpp"
Cohesion: 0.08
Nodes (21): "transcription refuses to run without audio or a model", "transcription rejects malformed and empty responses", "transcription reports HTTP errors", "transcription requires loopback and reports transport failures", "transcription sends multipart WAV data", "transcription settings can change between requests", "transcription skips non-speech placeholders", "transcription stops when asked" (+13 more)

### Community 73 - ".speak"
Cohesion: 0.17
Nodes (3): Narrator::Narrator(), read_exact(), synthesize()

### Community 74 - "Rig"
Cohesion: 0.16
Nodes (7): Rig, mutex, recorder, session, states, texts, transcriber

### Community 75 - "Rect"
Cohesion: 0.29
Nodes (6): Rect, bottom, left, right, top, inside()

### Community 76 - "HttpResponse"
Cohesion: 0.12
Nodes (11): WinHttpTransport::WinHttpTransport(), failure(), failure_from_last_error(), has_line_break(), query_header(), ScopedHandle, handle, HttpResponse (+3 more)

### Community 77 - "VoiceSession"
Cohesion: 0.12
Nodes (7): VoiceSession::capturing(), VoiceSession::join_worker(), VoiceSession, kMinRecordingMs, mutex_, stop_source_, worker_

### Community 78 - "IAudioRecorder"
Cohesion: 0.24
Nodes (4): VoiceSession::cancel(), VoiceSession::start(), VoiceSession::stop(), IAudioRecorder

### Community 79 - "test_hotkey.cpp"
Cohesion: 0.15
Nodes (12): "hotkey: formatting is canonical and round-trips", "hotkey manager: a binding owned by another app is reported as taken", "hotkey manager: a failed change keeps the working hotkey", "hotkey manager: a free binding becomes active", "hotkey manager: a taken binding can be retried once it is free", "hotkey manager: changing registers the new binding before releasing the old", "hotkey manager: re-applying the active binding does nothing", "hotkey manager: release and destruction unregister" (+4 more)

### Community 80 - "ChatResult"
Cohesion: 0.13
Nodes (12): ChatResult, http_status, input_tokens, message, output_tokens, status, stop_reason, tool_calls (+4 more)

### Community 81 - "test_guidance_step.cpp"
Cohesion: 0.13
Nodes (14): "parse_step: all highlight types accepted", "parse_step: DONE sentinel parses cleanly", "parse_step: element_id = 0 is valid", "parse_step: element_id not an integer rejected", "parse_step: element_id out of range rejected", "parse_step: empty instruction rejected", "parse_step: from JSON string", "parse_step: instruction too long rejected" (+6 more)

### Community 82 - "test_sse_parser.cpp"
Cohesion: 0.16
Nodes (13): Events, parse_bytewise(), parse_whole(), "SSE: a CRLF pair split across two chunks is one line break", "SSE: a single event is dispatched on the blank line", "SSE: an event without data is not dispatched", "SSE: an oversized line sets the overflow flag instead of growing without bound", "SSE: an unfinished event is not dispatched" (+5 more)

### Community 83 - "mock_server/main.cpp"
Cohesion: 0.31
Nodes (7): contains(), event(), finish_chunk(), last_user_text(), main(), pieces_of(), text_chunk()

### Community 84 - "IHttpTransport"
Cohesion: 0.36
Nodes (4): encode_query(), error_for(), list_voices(), stream()

### Community 86 - "read_step"
Cohesion: 0.36
Nodes (7): dial(), number(), read_step(), sequence(), string(), wireframe(), xy()

### Community 87 - "LabelBox"
Cohesion: 0.12
Nodes (20): label_bounds(), label_in_box(), label_in_circle(), LabelBox, bottom, cx, cy, left (+12 more)

### Community 88 - "Status"
Cohesion: 0.25
Nodes (8): AppController::hotkey_status(), Status, Active, Failed, Invalid, None, Taken, to_code()

### Community 89 - "credential_store.cpp"
Cohesion: 0.25
Nodes (3): WinCredentialStore, prefix_, WinCredentialStore::WinCredentialStore()

### Community 90 - "FakeTranscriber"
Cohesion: 0.11
Nodes (13): TranscriptionResult, error, http_status, ok, text, transport_outcome, FakeTranscriber, calls (+5 more)

### Community 91 - "hotkey.cpp"
Cohesion: 0.26
Nodes (10): Manager::active(), fail(), format(), key_from_name(), key_name(), NamedKey, key, lower (+2 more)

### Community 92 - "check_circle_relation.py"
Cohesion: 0.28
Nodes (7): check_case(), circle_relation(), describe_relation(), finite_number(), inside(), load_json(), main()

### Community 93 - "string"
Cohesion: 0.38
Nodes (8): done_marker(), finish_chunk(), sse(), text_chunk(), text_chunk_raw(), usage_chunk(), script_openai_reply(), script_reply()

### Community 94 - ".point_at"
Cohesion: 0.22
Nodes (4): OverlayWindow::clear(), OverlayWindow::return_to_cursor(), OverlayWindow::update_indicator(), OverlayWindow::update_indicator_visibility()

### Community 95 - "Circle"
Cohesion: 0.17
Nodes (13): circle_in_circle(), line_strictly_in_circle(), point_in_circle(), segments_cross(), Circle, radius, x, y (+5 more)

### Community 96 - "place_panel"
Cohesion: 0.19
Nodes (7): clamp_panel_size(), distance_squared(), place_panel(), scale(), Size, height, width

### Community 97 - "WebViewConfig"
Cohesion: 0.15
Nodes (9): WebViewConfig, background, developer_mode, drag_regions, parent, start_path, start_visible, ui_dir (+1 more)

### Community 98 - "FakeTransport"
Cohesion: 0.17
Nodes (9): FakeTransport, block_after_first_chunk, calls, chunks, content_type, last_request, on_request, outcome (+1 more)

### Community 99 - "capture_policy.cpp"
Cohesion: 0.33
Nodes (3): contains_case_insensitive(), is_excluded(), lower_ascii()

### Community 100 - "test_caption.cpp"
Cohesion: 0.17
Nodes (11): "caption: a code-only reply still has something to say", "caption: a huge reply is handled quickly and never captioned", "caption: a long reply is spoken but not captioned", "caption: a short plain reply is overlay-ready", "caption: a table stays in the panel", "caption: an indented code fence is skipped like any other", "caption: code identifiers and operators are not treated as emphasis", "caption: diagrams stay in the panel" (+3 more)

### Community 101 - "Layout"
Cohesion: 0.33
Nodes (6): Layout, Cycle, Dial, Free, Partition, Row

### Community 102 - "kokoro_download.cpp"
Cohesion: 0.35
Nodes (5): download(), installed(), pack_path(), valid_file(), verified()

### Community 103 - "HttpRequest"
Cohesion: 0.20
Nodes (8): HttpRequest, body, connect_timeout_ms, headers, idle_timeout_ms, method, public_asset, url

### Community 104 - "Player"
Cohesion: 0.13
Nodes (10): Player::clear(), Player::stop(), Player, Clip, pcm, text, voice, lesson_clips_ (+2 more)

### Community 105 - "LocalTranscriber"
Cohesion: 0.20
Nodes (8): LocalTranscriber, config_, LocalTranscriber::LocalTranscriber(), mutex_, TranscriptionConfig, base_url, model, make()

### Community 108 - "IllustratedStep"
Cohesion: 0.18
Nodes (8): IllustratedStep, caption, drawing, frames, memory, rotatable, source, rotate()

### Community 109 - "TargetResult"
Cohesion: 0.20
Nodes (7): TargetResult, error, monitor, window, WindowIdentityResult, error, identity

### Community 110 - "Frame"
Cohesion: 0.18
Nodes (8): Frame, bgra, height, stride, width, FrameResult, error, frame

### Community 111 - "TraceTransport"
Cohesion: 0.20
Nodes (8): WinHttpTransport, session_, TraceTransport, calls, chunks, first_body, model, status

### Community 112 - "GroundedElement"
Cohesion: 0.22
Nodes (9): GroundedElement, control, height, id, label, source, width, x (+1 more)

### Community 113 - "ChatStatus"
Cohesion: 0.17
Nodes (12): status_for(), ChatStatus, AuthFailed, BadRequest, BadResponse, Cancelled, NetworkError, NotConfigured (+4 more)

### Community 114 - "Restore"
Cohesion: 0.18
Nodes (7): Restore, hwnd, window, RestoreForeground, window, Window, hwnd

### Community 115 - "EncodedFrameResult"
Cohesion: 0.20
Nodes (5): base64_encode(), encode_png(), EncodedFrameResult, base64, error

### Community 118 - "placement.h"
Cohesion: 0.22
Nodes (7): Point, x, y, Result, dpi, monitor, rect

### Community 119 - "link"
Cohesion: 0.27
Nodes (10): def(), fe(), link(), linkInText(), #n(), Q(), qe(), #r() (+2 more)

### Community 120 - "check_geometry.ps1"
Cohesion: 0.28
Nodes (3): Get-Distance(), Test-CrossingStrokes(), Test-InsideBoth()

### Community 122 - "DrawingStream"
Cohesion: 0.17
Nodes (7): DrawingStream::finish(), DrawingStream::plan(), DrawingStream, body_, oversized_, tail_, round_str()

### Community 124 - "collect_pointing_candidates"
Cohesion: 0.08
Nodes (26): ActiveMatch, ambiguous, hit, center_of(), collect_pointing_buttons(), collect_pointing_candidates(), desktop_or_taskbar(), find_active_control() (+18 more)

### Community 125 - "repeat_hint"
Cohesion: 0.36
Nodes (3): comparison_key(), one_edit_or_same(), repeat_hint()

### Community 126 - "text.cpp"
Cohesion: 0.33
Nodes (4): is_printable_ascii_token(), to_lower_ascii(), trim_ascii(), truncate_utf8()

### Community 127 - "bridge.js"
Cohesion: 0.33
Nodes (7): handlers, hasHost, logToHost(), send(), start(), buildMessage(), validateHostMessage()

### Community 128 - "L"
Cohesion: 0.22
Nodes (9): blockquote(), ge(), heading(), hr(), L(), lheading(), table(), tablecell() (+1 more)

### Community 129 - "Session"
Cohesion: 0.25
Nodes (5): Narrator::ensure_session(), Session, process_, reader_, writer_

### Community 130 - "capture_one"
Cohesion: 0.29
Nodes (3): capture_one(), make_device(), query_dxgi()

### Community 131 - ".taskbar_controls"
Cohesion: 0.43
Nodes (3): combine_and(), make_int_cond(), make_string_cond()

### Community 134 - "CancellableRequest"
Cohesion: 0.25
Nodes (4): CancellableRequest, cancelled, handle, mutex

### Community 135 - "Monitor"
Cohesion: 0.25
Nodes (6): Monitor, bounds, dpi, work, full_hd(), input_for()

### Community 136 - "Catalog"
Cohesion: 0.28
Nodes (6): Catalog, error, voices, Voice, id, name

### Community 137 - "HttpOutcome"
Cohesion: 0.17
Nodes (12): HttpOutcome, Cancelled, Completed, ConnectFailed, Failed, InvalidRequest, Timeout, TlsFailed (+4 more)

### Community 138 - "FakeRegistrar"
Cohesion: 0.18
Nodes (6): FakeRegistrar, calls, fail_everything, ours, taken_elsewhere, must_parse()

### Community 139 - "IRegistrar"
Cohesion: 0.29
Nodes (3): Manager::Manager(), Manager::release(), IRegistrar

### Community 141 - "stringifyValue"
Cohesion: 0.25
Nodes (7): booleanToString, lookupAccessor(), lookupGetter(), numberToString, objectToString, stringifyValue(), unapply()

### Community 142 - "onError"
Cohesion: 0.25
Nodes (7): constructor(), onError(), parseMarkdown(), use(), walkTokens(), x(), z()

### Community 143 - "Walkthrough"
Cohesion: 0.33
Nodes (6): illustrate_pointer(), prepared_example(), PreparedExample, LocalWorldCube, VectorProjection, Walkthrough

### Community 144 - "ChatMessage"
Cohesion: 0.25
Nodes (8): role_name(), ChatMessage, role, text, Role, Assistant, System, User

### Community 145 - "State"
Cohesion: 0.29
Nodes (7): State, Detecting, Done, Idle, Observing, Planning, Showing

### Community 146 - "Block"
Cohesion: 0.40
Nodes (3): Block, bytes, header

### Community 147 - "test_canvas_shape.cpp"
Cohesion: 0.29
Nodes (5): "Canvas actions use the actual bounds of complete draw entries", "Canvas rejects invalid and off-canvas actions atomically", "Canvas resize applies signed deltas and preserves primitive geometry", "Resizing a compound shape keeps its fixed-size labels attached", Spans

### Community 148 - "Binding"
Cohesion: 0.16
Nodes (10): Binding, key, modifiers, RegisterOutcome, AlreadyTaken, Failed, Ok, Registrar (+2 more)

### Community 149 - "clone"
Cohesion: 0.38
Nodes (7): addToSet(), cleanArray(), clone(), cloneSet(), objectHasOwnProperty, _resolveObjectOption(), _resolveSetOption()

### Community 150 - "#e"
Cohesion: 0.33
Nodes (7): blockTokens(), #e(), infiniteLoopError(), inlineTokens(), lex(), #t(), ze()

### Community 152 - "Input"
Cohesion: 0.29
Nodes (6): Input, cursor, gap_dip, margin_dip, monitors, panel_dip

### Community 153 - "capture_target.cpp"
Cohesion: 0.60
Nodes (4): identify_window(), is_buddy_window(), resolve_foreground_target(), resolve_target()

### Community 154 - "GdiplusScope"
Cohesion: 0.33
Nodes (3): GdiplusScope, ok, token

### Community 155 - "CaptureState"
Cohesion: 0.33
Nodes (4): CaptureState, frame_available, mutex, ready

### Community 156 - "_slicedToArray"
Cohesion: 0.33
Nodes (6): _arrayLikeToArray(), _arrayWithHoles(), _iterableToArrayLimit(), _nonIterableRest(), _slicedToArray(), _unsupportedIterableToArray()

### Community 157 - "P"
Cohesion: 0.33
Nodes (6): code(), codespan(), html(), ke(), P(), text()

### Community 158 - "Result"
Cohesion: 0.29
Nodes (3): Result, bytes, error

### Community 159 - "MonitorTarget"
Cohesion: 0.40
Nodes (3): MonitorTarget, bounds, monitor

### Community 160 - "test_push_to_talk.cpp"
Cohesion: 0.29
Nodes (5): "push to talk: a quick tap keeps recording until the next press", "push to talk: a reset forgets the recording", "push to talk: holding records and releasing sends", "push to talk: the tap window has a sharp edge", "push to talk: unreadable key state behaves like a tap"

### Community 162 - "ChatSink"
Cohesion: 0.33
Nodes (3): decode_whole_response(), ChatSink, on_text

### Community 163 - "Arrow"
Cohesion: 0.40
Nodes (5): Arrow, x1, x2, y1, y2

### Community 164 - "Backdrop"
Cohesion: 0.40
Nodes (5): Backdrop, height, width, x, y

### Community 165 - "Pulse"
Cohesion: 0.40
Nodes (5): Pulse, duration_ms, radius, x, y

### Community 166 - "theme.js"
Cohesion: 0.33
Nodes (4): applyTheme(), buildThemeChoices(), isColor(), TOKENS

### Community 168 - "de"
Cohesion: 0.40
Nodes (5): Be(), de(), emStrong(), image(), me()

### Community 169 - "vcpkg.json"
Cohesion: 0.40
Nodes (4): builtin-baseline, dependencies, name, version-string

### Community 171 - "element_grounding.cpp"
Cohesion: 0.24
Nodes (12): contains(), end(), merge_observation(), PixelRect, height, width, x, y (+4 more)

### Community 172 - "WindowIdentity"
Cohesion: 0.50
Nodes (3): WindowIdentity, process_name, title

### Community 173 - "Voice"
Cohesion: 0.50
Nodes (4): find(), Voice, id, sha256

### Community 174 - "AppController::DeltaBuffer"
Cohesion: 0.40
Nodes (4): AppController::DeltaBuffer, flush_scheduled, mutex, pending

### Community 175 - "resume"
Cohesion: 1.00
Nodes (3): AsyncGenerator(), resume(), settle()

### Community 180 - "ProviderCase"
Cohesion: 0.40
Nodes (5): ProviderCase, cloud, id, model, url

### Community 184 - "Fixture"
Cohesion: 0.32
Nodes (3): Fixture, instance, window

### Community 188 - "State"
Cohesion: 0.40
Nodes (5): State, Error, Idle, Listening, Transcribing

## Knowledge Gaps
- **764 isolated node(s):** `window`, `bounds`, `center`, `icon`, `label` (+759 more)
  These have ≤1 connection - possible missing edges. (Counts symbols only; 1741 node(s) total have ≤1 connection when file, concept and rationale nodes are included.)
- **22 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `App` connect `App` to `AppController`, `.tray_data`, `wstring`, `OverlayWindow`, `string`, `WasapiRecorder`, `MainWindow`, `WinHotkeyRegistrar`, `.notify`, `ManagedWhisper`, `Narrator`, `UiDispatcher`, `PanelWindow`, `PushToTalk`, `VoiceSession`, `.start`, `credential_store.cpp`, `Player`, `.handle`, `TraceTransport`?**
  _High betweenness centrality (0.092) - this node is a cross-community bridge._
- **Are the 19 inferred relationships involving `Deps` (e.g. with `.advance_named_guidance()` and `.begin_chat()`) actually correct?**
  _`Deps` has 19 INFERRED edges - model-reasoned connections that need verification._
- **What connects `window`, `bounds`, `center` to the rest of the system?**
  _764 weakly-connected nodes found - possible missing edges._
- **Should `protocol.cpp` be split into smaller, more focused modules?**
  _Cohesion score 0.06749482401656315 - nodes in this community are weakly interconnected._
- **Why does `AppController` connect `AppController` to `.on_message`, `theme.cpp`, `Settings`, `string`, `.begin_chat`, `Walkthrough`, `ChatMessage`, `Deps`, `Status`, `App`, `Harness`, `Manager`, `pointer_lesson.cpp`, `NamedGuide`?**
  _High betweenness centrality (0.087) - this node is a cross-community bridge._
- **Should `.on_message` be split into smaller, more focused modules?**
  _Cohesion score 0.03815261044176707 - nodes in this community are weakly interconnected._
- **Why does `PanelWindow` connect `PanelWindow` to `WebViewHost`, `string`, `MainWindow`, `panel_window.cpp`, `App`?**
  _High betweenness centrality (0.058) - this node is a cross-community bridge._