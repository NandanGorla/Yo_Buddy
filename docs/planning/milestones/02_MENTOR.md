# mentor milestones

Proposed for owner review, 2 December 2026. Historical baseline IDs ending in `-base` mean the existing implementation described in STATUS.md. References resolve in [product research](../PRODUCT_REFERENCES.md). Each block is a standalone implementation brief. Scope approval and acceptance are separate decisions.

## M5a.1 Circle to Ask

Partial, target capture exists. **Dependencies** M4.1. **References** B1, B2, A1. Moderate complexity, medium reasoning.

```text
Deliver M5a.1 Circle to Ask for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Partial, target capture exists. Confirm dependencies M4.1 and record unmet gates. Preserve user changes.

Outcome and feature to add: Select a region in either direction, preview actual pixels, cancel or attach to one question, retain the crop-to-screen transform.
Scope boundary: No automatic periodic capture.
Reuse and entry points: src/platform/{screen_capture.cpp,capture_target.cpp}, src/core/{placement.cpp,capture_policy.cpp}, src/app/overlay_window.cpp. Proposed implementation stack: Win32, WGC/D3D11, Direct2D and monitor coordinates. Add the smallest component serving the stated feature. Product references: B1 B2 A1 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Check Windows SDK support for the actual display/capture operation and the DPI context of each window. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Bind preview approval to immutable request, pixels and destination. Invalidate on change. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Measure capture latency, memory per frame and redraw when hidden. Record the workload, configuration and baseline with the result.
Failure cases: Region crossing monitor seam, zero area and resized target.
Unit, integration and regression work: Test coordinate transforms and consent expiry. Integrate a Buddy-owned window with known pixels. Regress negative origins and capture exclusion. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: Circle two neighbouring objects separately. Only the selected crop reaches the mock destination and highlights map back to the correct object after DPI conversion. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```

## M5a.2 Ground and guide one step

Prototype, controller handlers incomplete. **Dependencies** M5a.1. **References** A1, B2. High complexity, high reasoning.

```text
Deliver M5a.2 Ground and guide one step for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Prototype, controller handlers incomplete. Confirm dependencies M5a.1 and record unmet gates. Preserve user changes.

Outcome and feature to add: Wire UIA, labelled OCR/vision fallback and stable target IDs to start/next/stop. Re-observe with consent, verify completion or offer manual Next.
Scope boundary: Guidance only. Keep input injection and JetBrains out.
Reuse and entry points: src/core/{guidance_loop.cpp,element_grounding.cpp,drawing_lesson.cpp}, src/app/app_controller.cpp, ui/js/panel.js. Proposed implementation stack: C++ validated data and HTML canvas/DOM in the existing WebView2. Add the smallest component serving the stated feature. Product references: A1 B2 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Compare the existing validated primitives or grounding types to the fixture. Inspect the product evidence and the active provider’s limits. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Treat model, OCR and asset text as untrusted. Never derive execution authority from a lesson. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Measure step render and first audible cue. Bound object count, depth and traversal. Record the workload, configuration and baseline with the result.
Failure cases: Duplicate labels, OCR failure, scroll, stale observation and lost permission.
Unit, integration and regression work: Unit-test semantic validation. Integrate model fixtures through the controller and drawing surface. Regress freehand ink, existing pointer lesson and plain chat. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: For three owned UI fixtures including empty UIA, highlight the requested control or abstain on ambiguity. After a layout change invalidate the old target. Manual Next always works. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```

## M6.1 Narrated general 2D lessons

Working-tree prototype. **Dependencies** M2.1, M3.1. **References** A1, A2. Moderate complexity, medium reasoning.

```text
Deliver M6.1 Narrated general 2D lessons for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Working-tree prototype. Confirm dependencies M2.1 M3.1 and record unmet gates. Preserve user changes.

Outcome and feature to add: Render validated primitives, arrows, labels and ordered reveals with speech/ink on the drawing canvas. Assess concepts and spatial correctness separately.
Scope boundary: Keep the pointer lesson as one regression. No per-topic dispatch table.
Reuse and entry points: src/core/{guidance_loop.cpp,element_grounding.cpp,drawing_lesson.cpp}, src/app/app_controller.cpp, ui/js/panel.js. Proposed implementation stack: C++ validated data and HTML canvas/DOM in the existing WebView2. Add the smallest component serving the stated feature. Product references: A1 A2 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Compare the existing validated primitives or grounding types to the fixture. Inspect the product evidence and the active provider’s limits. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Treat model, OCR and asset text as untrusted. Never derive execution authority from a lesson. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Measure step render and first audible cue. Bound object count, depth and traversal. Record the workload, configuration and baseline with the result.
Failure cases: Conflicting labels, invalid refs, overlapping nodes and user interruption.
Unit, integration and regression work: Unit-test semantic validation. Integrate model fixtures through the controller and drawing surface. Regress freehand ink, existing pointer lesson and plain chat. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: Use at least five unseen topics across three domains. Each relationship, label and narrated change must match the prompt, with unclipped text at minimum size. Publish per-topic failures. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```

## M6.2 Rotatable 3D lessons

Working-tree geometry, quality unverified. **Dependencies** M6.1. **References** A1. High complexity, high reasoning.

```text
Deliver M6.2 Rotatable 3D lessons for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Working-tree geometry, quality unverified. Confirm dependencies M6.1 and record unmet gates. Preserve user changes.

Outcome and feature to add: Use a bounded scene, camera orbit, axes and stable labels. Compare CPU projection to GPU rendering on the same scenes.
Scope boundary: Defer arbitrary scripts, imported 3D assets and a permanent GPU context.
Reuse and entry points: src/core/{guidance_loop.cpp,element_grounding.cpp,drawing_lesson.cpp}, src/app/app_controller.cpp, ui/js/panel.js. Proposed implementation stack: C++ validated data and HTML canvas/DOM in the existing WebView2. Add the smallest component serving the stated feature. Product references: A1 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Compare the existing validated primitives or grounding types to the fixture. Inspect the product evidence and the active provider’s limits. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Treat model, OCR and asset text as untrusted. Never derive execution authority from a lesson. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Measure step render and first audible cue. Bound object count, depth and traversal. Record the workload, configuration and baseline with the result.
Failure cases: Degenerate camera, invalid coordinates, device loss and reduced motion.
Unit, integration and regression work: Unit-test semantic validation. Integrate model fixtures through the controller and drawing surface. Regress freehand ink, existing pointer lesson and plain chat. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: Orbit a tilted prism and a two-body scene, verify relative geometry and label attachment from three angles. Drag/keyboard rotation and reset agree. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```

## M6.3 Follow up, save and replay

Partial, pointer replay in session. **Dependencies** M6.1. **References** A1, E1. Moderate complexity, medium reasoning.

```text
Deliver M6.3 Follow up, save and replay for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Partial, pointer replay in session. Confirm dependencies M6.1 and record unmet gates. Preserve user changes.

Outcome and feature to add: Address a selected diagram object by ID, edit only the referenced relation in a validated revision and persist an explicitly saved lesson with its steps.
Scope boundary: Store lessons locally. Defer general personal memory to M12.1.
Reuse and entry points: src/core/{guidance_loop.cpp,element_grounding.cpp,drawing_lesson.cpp}, src/app/app_controller.cpp, ui/js/panel.js. Proposed implementation stack: C++ validated data and HTML canvas/DOM in the existing WebView2. Add the smallest component serving the stated feature. Product references: A1 E1 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Compare the existing validated primitives or grounding types to the fixture. Inspect the product evidence and the active provider’s limits. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Treat model, OCR and asset text as untrusted. Never derive execution authority from a lesson. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Measure step render and first audible cue. Bound object count, depth and traversal. Record the workload, configuration and baseline with the result.
Failure cases: Old file version, deleted object, corrupt lesson and cancelled speech.
Unit, integration and regression work: Unit-test semantic validation. Integrate model fixtures through the controller and drawing surface. Regress freehand ink, existing pointer lesson and plain chat. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: Close and reopen an explicitly saved lesson offline, select an object and replay the same steps. Unrelated objects keep IDs. A stale follow-up asks for clarification. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```

## M6.4 Interactive teaching examples

Planned. **Dependencies** M6.1. **References** A1. Moderate complexity, medium reasoning.

```text
Deliver M6.4 Interactive teaching examples for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Planned. Confirm dependencies M6.1 and record unmet gates. Preserve user changes.

Outcome and feature to add: Start with allowlisted parameterised examples, such as changing a slope or array index. Bound state and render using the scene vocabulary.
Scope boundary: No arbitrary generated JavaScript, external navigation or plugin access.
Reuse and entry points: src/core/{guidance_loop.cpp,element_grounding.cpp,drawing_lesson.cpp}, src/app/app_controller.cpp, ui/js/panel.js. Proposed implementation stack: C++ validated data and HTML canvas/DOM in the existing WebView2. Add the smallest component serving the stated feature. Product references: A1 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Compare the existing validated primitives or grounding types to the fixture. Inspect the product evidence and the active provider’s limits. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Treat model, OCR and asset text as untrusted. Never derive execution authority from a lesson. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Measure step render and first audible cue. Bound object count, depth and traversal. Record the workload, configuration and baseline with the result.
Failure cases: Large values, bad scene, navigation attempt and runaway updates.
Unit, integration and regression work: Unit-test semantic validation. Integrate model fixtures through the controller and drawing surface. Regress freehand ink, existing pointer lesson and plain chat. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: Two independently authored examples change only declared parameters. Invalid input, URL or host request is rejected and returning to the lesson works offline. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```

## M9.1 Application-aware tutoring

Planned. **Dependencies** M5a.2, M6.1. **References** A1, B2. Moderate complexity, medium reasoning.

```text
Deliver M9.1 Application-aware tutoring for Buddy, the existing Windows desktop mentor. Work only when the owner authorises this milestone. Inspect PROJECT.md, STATUS.md, MILESTONES.md, TESTING.md, README.md, LICENSE, THIRD_PARTY_NOTICES.md and the current diff. Baseline: Planned. Confirm dependencies M5a.2 M6.1 and record unmet gates. Preserve user changes.

Outcome and feature to add: Add owner-selectable Unreal, Rider and PyCharm profiles with versioned vocabulary and grounded walkthrough hints.
Scope boundary: Defer M5b IDE/plugin data access until separately requested.
Reuse and entry points: src/core/{guidance_loop.cpp,element_grounding.cpp,drawing_lesson.cpp}, src/app/app_controller.cpp, ui/js/panel.js. Proposed implementation stack: C++ validated data and HTML canvas/DOM in the existing WebView2. Add the smallest component serving the stated feature. Product references: A1 B2 in docs/planning/PRODUCT_REFERENCES.md.
Research before choosing a new dependency: Compare the existing validated primitives or grounding types to the fixture. Inspect the product evidence and the active provider’s limits. Obtain approval for migrations, paid calls, new privileged access and large installs.
Security and privacy: Treat model, OCR and asset text as untrusted. Never derive execution authority from a lesson. Keep credentials, captures and private content out of diagnostics. Allow cancellation and represent unavailable capabilities explicitly.
Performance: Measure step render and first audible cue. Bound object count, depth and traversal. Record the workload, configuration and baseline with the result.
Failure cases: Unknown application version, empty accessibility tree and wrong profile.
Unit, integration and regression work: Unit-test semantic validation. Integrate model fixtures through the controller and drawing surface. Regress freehand ink, existing pointer lesson and plain chat. Exercise the named failure cases and prove they meet the boundary above. Build affected Debug and Release configurations, execute current and new tests, and report actual counts.
Manual acceptance and success criteria: One representative task per app highlights a verified control or gives a manual alternative. Switching projects or apps clears stale targets. Use only Buddy-owned fixtures for automated input. Record the exact steps, expected result and status for physical or account-dependent checks.
Recovery: isolate the change behind its feature setting or adapter. On failure disable it, release its subscriptions/workers and preserve the previous working path and user data. Migrate stored data transactionally, using a tested restorable pre-migration copy when needed.
Update STATUS.md with evidence and UNTESTED items, TESTING.md with reproduction, and MILESTONES.md with state. Update README.md only for delivered user behaviour, PROJECT.md only for approved decisions and THIRD_PARTY_NOTICES.md only for actual new material. Stop at this milestone. No commits, tags, pushes, resets or external sends. Owner accepts or defers.
```
