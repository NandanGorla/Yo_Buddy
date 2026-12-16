# Desktop surfaces

Check [prerequisites](../RELEASE_ROADMAP.md#milestone-directory) and [working rules](../../../PROJECT.md#working-rules) before starting. The [product references](../PRODUCT_REFERENCES.md) explain the evidence IDs.

## M8.1 Typed activities and arbitration

Build a bounded in-process typed activity feed with priority, deadlines, coalescing and scoped subscriptions. Connect voice, lesson and timer fixtures. No new service or public API.

Start with the [existing activity arbiter](../../../src/core/activity_feed.cpp) and its permission priority test. The remaining work is desktop integration.

- **Failure cases** — Slow subscriber, duplicate ID, out-of-order progress and queue overflow.
- **Acceptance** — A pending permission survives 1,000 routine events, expired events disappear, cancellation wins and shutdown unsubscribes all listeners.
- **Implementation** — [Windows surfaces](#windows-surfaces) · Evidence C1, D1 · moderate complexity, medium reasoning

## M8.2 Island prototype and accessible shell

Prototype first. Compare the compact native/expanded WebView approach to one WebView surface and native composition. Ship the owner-approved prototype after measuring keyboard use, visuals and idle cost. Optional surface. Capsule geometry and styling need owner exploration.

- **Failure cases** — Monitor removed, fullscreen, renderer crash and permission during DND.
- **Acceptance** — Show collapsed, peek, expanded and actionable states without stealing editor focus on passive events. Tab/Esc, contrast, reduced motion and fullscreen suppression pass on two DPI settings.
- **Implementation** — [Windows surfaces](#windows-surfaces) · Evidence C1, D1, D2 · high complexity, high reasoning

## M8.3 Edge workbench and onboarding

Extend the existing settings and themes with an edge workbench. Provide keyboard/edge reveal, pinning, current lesson controls, reference pins, settings tour and independent visibility. Reuse theme tokens. Keep chat in main and ink on canvas. No privileged file previewers.

Support importing, editing and exporting validated theme tokens with live preview and a contrast check. Keep the cursor controls usable with the workbench closed. Offer opt-in startup with Windows.

- **Failure cases** — Monitor seam, missing reference, minimum width and conflicting shortcuts.
- **Acceptance** — Reopen a pinned lesson and note, pause/replay, switch all five themes and return focus with Esc. First run works without a model.
- **Implementation** — [Windows surfaces](#windows-surfaces) · Evidence E1, C1 · moderate complexity, medium reasoning

## Windows surfaces

**Proposed approach** — Win32 host, Direct2D, existing WebView2 surfaces and theme tokens.

Start in `src/app/{main.cpp,overlay_window.cpp,panel_window.cpp}`, `src/core/{protocol.cpp,placement.cpp,theme.cpp}`, `ui/js/{main.js,panel.js}`.

- Use the same interaction in the existing host and any candidate spike. Check OS build, accessibility, focus and composition support.
- Origin-check typed messages. Display alone must never grant focus, capture or tool permission.
- Measure full-tree idle memory, UI-thread stalls and first frame during expansion.
- Unit-test transitions, queue or placement with a fake clock. Integrate Buddy-owned windows. Check for regressions in keyboard focus, hidden mode, DPI and theme changes.
