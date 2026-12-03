# stabilisation milestones

Proposed for owner review, 2 December 2026. Historical baseline IDs ending in `-base` mean the existing implementation described in STATUS.md. References resolve in [product research](../PRODUCT_REFERENCES.md). Each block is a standalone implementation brief. Scope approval and acceptance are separate decisions.

## M2.1 General drawing on a real local model

Partial, observed model failure. **Dependencies** M2. **References** A1, A2. High complexity, high reasoning.

```text
Deliver M2.1 General drawing on a real local model for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Partial, observed model failure. Confirm dependencies M2 and record unmet gates. Preserve user changes.

Outcome and feature to add: Run unfamiliar teaching questions through normal chat, format negotiation and bounded scene validation. Record exact model, build, response and visible result with synthetic content.
Scope boundary: Provider/drawing compatibility only. Defer new rendering engines and universal accuracy claims.
Reuse and entry points: src/providers/{provider.h,openai_compat.cpp,anthropic.cpp}, src/app/app_controller.cpp. Proposed implementation stack: C++ provider adapters, WinHTTP and mock server. Add the smallest component serving the stated feature. Product references: A1 A2 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Consult the configured endpoint’s supported API and a mock trace. Record unknown capabilities separately from tested negative results. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Bind credential to canonical origin and provider, redact keys, block silent remote fallback. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Measure first token, tokens/s and cancelled-request lifetime. Record the workload, configuration and baseline with the result.
Failure cases: Unsupported schema, malformed or fenced output, offline, cancelled and retry exhaustion must yield actionable feedback and no incorrect scene.
Unit, integration and regression work: Unit-test capability and error decisions. Integrate the mock server with the real controller. Regress cancellation and stream decoding. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: With local Gemma, draw a binary search step, water cycle and a rotated solid using accurate labelled relations plus two owner-chosen unseen topics. Plain chat stays plain. Document per-prompt pass/fail and any unsupported capability. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```

## M1.6 Shell and provider acceptance

Built, physical checks pending. **Dependencies** M1, M1.5, M2b. **References** A2. Moderate complexity, medium reasoning.

```text
Deliver M1.6 Shell and provider acceptance for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Built, physical checks pending. Confirm dependencies M1 M1.5 M2b and record unmet gates. Preserve user changes.

Outcome and feature to add: Exercise chat stream, Stop, credential origin changes and tray/focus across configured local and opt-in remote adapters.
Scope boundary: Real paid calls require separate permission. Keep M1, M1.5 and M2b history.
Reuse and entry points: src/providers/{provider.h,openai_compat.cpp,anthropic.cpp}, src/app/app_controller.cpp. Proposed implementation stack: C++ provider adapters, WinHTTP and mock server. Add the smallest component serving the stated feature. Product references: A2 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Consult the configured endpoint’s supported API and a mock trace. Record unknown capabilities separately from tested negative results. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Bind credential to canonical origin and provider, redact keys, block silent remote fallback. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Measure first token, tokens/s and cancelled-request lifetime. Record the workload, configuration and baseline with the result.
Failure cases: Redirect, wrong origin, app running elevated, unavailable provider and second instance.
Unit, integration and regression work: Unit-test capability and error decisions. Integrate the mock server with the real controller. Regress cancellation and stream decoding. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: A mock cross-origin switch sends zero old credentials. Stop ends visible generation. Owner verifies real hotkey, drag and focus return, and records provider-specific account results. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```

## M3.1 Natural narration and interruption

Partial, historical timing. **Dependencies** M3-base. **References** A1, A2. High complexity, high reasoning.

```text
Deliver M3.1 Natural narration and interruption for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Partial, historical timing. Confirm dependencies M3-base and record unmet gates. Preserve user changes.

Outcome and feature to add: Correlate clause text, validated drawing and first device buffer by lesson/step ID. Speak one stable clause early if available. Add stop and replay. Compare bundled Heart and selected ElevenLabs voice.
Scope boundary: Keep live text responsive. No new mandatory voice or cloud spending.
Reuse and entry points: src/app/voice_session.cpp, src/platform/{wasapi_recorder.cpp,kokoro_voice.cpp,elevenlabs_player.cpp}, src/narrator/main.cpp. Proposed implementation stack: WASAPI, existing CPU helper and streaming adapters. Add the smallest component serving the stated feature. Product references: A1 A2 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Check the configured recogniser/narrator format, device clock and release rights for any optional weights. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Capture only on deliberate input, keep mic samples ephemeral, confirm paid test separately. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Trace release → transcript → text → first device buffer and stop → silence. Record the workload, configuration and baseline with the result.
Failure cases: Audio loss, muted voice, unavailable key and slow synthesis allow text and manual Next.
Unit, integration and regression work: Unit-test transitions with a fake clock. Integrate recorded synthetic speech or PCM. Regress mute, rapid restart and stale callbacks. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: Produce cold/warm p50/p95 and interruption traces for 20 trials. No stale syllable or late caption advances a cancelled step. Human review confirms the highlighted sentence matches the drawing. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```

## M3.2 Editable dictation

Partial, loopback STT exists. **Dependencies** M3-base. **References** B1, B2, F1. Moderate complexity, medium reasoning.

```text
Deliver M3.2 Editable dictation for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Partial, loopback STT exists. Confirm dependencies M3-base and record unmet gates. Preserve user changes.

Outcome and feature to add: Show an editable transcript after hold or toggle, allow explicit submit or discard. Compare endpoint with an optional local ASR worker before choosing a download.
Scope boundary: Defer global insertion outside Buddy until desktop action permission exists.
Reuse and entry points: src/app/voice_session.cpp, src/platform/{wasapi_recorder.cpp,kokoro_voice.cpp,elevenlabs_player.cpp}, src/narrator/main.cpp. Proposed implementation stack: WASAPI, existing CPU helper and streaming adapters. Add the smallest component serving the stated feature. Product references: B1 B2 F1 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Check the configured recogniser/narrator format, device clock and release rights for any optional weights. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Capture only on deliberate input, keep mic samples ephemeral, confirm paid test separately. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Trace release → transcript → text → first device buffer and stop → silence. Record the workload, configuration and baseline with the result.
Failure cases: Missing model, silence, unplugged mic, elevated foreground and shortcut collision.
Unit, integration and regression work: Unit-test transitions with a fake clock. Integrate recorded synthetic speech or PCM. Regress mute, rapid restart and stale callbacks. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: Ten prerecorded noisy/quiet utterances produce a WER and release-to-text report. Edited text alone reaches chat and Cancel sends zero bytes to chat. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```

## M4.1 Capture, focus and mixed DPI

Built, physical checks pending. **Dependencies** M4-base. **References** A1, B1. High complexity, high reasoning.

```text
Deliver M4.1 Capture, focus and mixed DPI for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Built, physical checks pending. Confirm dependencies M4-base and record unmet gates. Preserve user changes.

Outcome and feature to add: Verify actual screenshot preview, crop, exclusion of Buddy windows, focus and cursor marker on real display layouts.
Scope boundary: No background observation or unrelated app manipulation in tests.
Reuse and entry points: src/platform/{screen_capture.cpp,capture_target.cpp}, src/core/{placement.cpp,capture_policy.cpp}, src/app/overlay_window.cpp. Proposed implementation stack: Win32, WGC/D3D11, Direct2D and monitor coordinates. Add the smallest component serving the stated feature. Product references: A1 B1 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Check Windows SDK support for the actual display/capture operation and the DPI context of each window. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Bind preview approval to immutable request, pixels and destination. Invalidate on change. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Measure capture latency, memory per frame and redraw when hidden. Record the workload, configuration and baseline with the result.
Failure cases: Monitor disconnect, protected content, moved window, endpoint switch and stale preview.
Unit, integration and regression work: Test coordinate transforms and consent expiry. Integrate a Buddy-owned window with known pixels. Regress negative origins and capture exclusion. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: On 100% and 150% displays including negative coordinates, fixture highlights lie inside the reference control. Pixel checks find zero Buddy overlay pixels in approved images. Revoking consent blocks send. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```
