# Automation and extensions

Check [prerequisites](../RELEASE_ROADMAP.md#milestone-directory) and [working rules](../../../PROJECT.md#working-rules) before starting. The [product references](../PRODUCT_REFERENCES.md) explain the evidence IDs.

## M14.1 User-configured routines and triggers

Schedule explicit workflows, support recurrence, event triggers, inspect/edit/cancel, activity history and manual replay of a saved successful sequence. No performing a sensitive step on a remembered approval.

- **Failure cases** — DST shift, restart between steps, missed trigger and scope revoked.
- **Acceptance** — A recurring fixture executes once per agreed occurrence, skips a disabled trigger, and pauses at a fresh write boundary. Audit includes outcomes without private payloads.
- **Implementation** — [Approved actions](06_ACTIONS.md#approved-actions) · Evidence B1, C1 · moderate complexity, medium reasoning

## M14.2 Opt-in suggestions and app integrations

Suggest actions from individually enabled, documented context sources. Preview the plan, accept/modify/dismiss and disable the source. No continuous screen sampling, automatic outbound work or mandatory location.

- **Failure cases** — Stale source, offline integration and a suggestion conflicting with DND.
- **Acceptance** — With all sources off, zero observations. Dismissing a suggestion produces zero actions. An accepted plan follows normal grants and can be cancelled.
- **Implementation** — [Approved actions](06_ACTIONS.md#approved-actions) · Evidence A1, B1 · moderate complexity, medium reasoning

## M14.3 Versioned local activity API

Expose a current-user authenticated, versioned local channel for declared activities with bounded messages, identities and subscription handles. No network listener or host code execution.

- **Failure cases** — Incompatible version, flood, slow client and invalid frame.
- **Acceptance** — Two fixture clients negotiate a version. Spoofed identity and over-size events are refused. Disconnect removes all subscriptions.
- **Implementation** — [Extension isolation](#extension-isolation) · Evidence C1, D2 · moderate complexity, medium reasoning

## M14.4 Isolated plugin SDK and script activities

Define manifests, grants, lifecycle and an isolated extension worker. Demonstrate one activity and one tool with a declarative script entry and bounded outputs. No general-purpose third-party DLL inside the host. Disable execution if effective sandbox is unproven.

- **Failure cases** — Package tampering, undeclared access, runaway script and revoke during operation.
- **Acceptance** — A fixture extension publishes an activity. It cannot access undeclared files/network. A timeout terminates its worker and the host keeps operating.
- **Implementation** — [Extension isolation](#extension-isolation) · Evidence D1, D2 · high complexity, high reasoning

## M14.5 Declarative desktop widgets

Render bounded widget descriptions using theme tokens and read-only event subscriptions. Provide keyboard placement and removal. No widget-provided arbitrary web pages or privileged frontend bridge.

- **Failure cases** — Invalid manifest, missing provider and event flood.
- **Acceptance** — A clock and resource widget run without a model, saved positions survive DPI changes, and disabling them ends all subscriptions.
- **Implementation** — [Extension isolation](#extension-isolation) · Evidence D1, E1 · moderate complexity, medium reasoning

## Extension isolation

**Proposed approach** — Versioned host broker and isolated on-demand worker.

Start in `src/core/protocol.cpp`, `src/app/app_controller.cpp`, `src/platform`, `CMakeLists.txt`.

- Verify pipe ACLs, integrity level, process restrictions and revocation with the restricted fixture identity.
- Per-extension identity, capability allowlist and revocation. Reject untrusted code in the host.
- Measure idle worker count, IPC p95, restart and backpressure.
- Unit-test manifests and version negotiation. Integrate an isolated test producer. Check for regressions in malformed, oversized and stale events.
