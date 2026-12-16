# Actions and agents

Check [prerequisites](../RELEASE_ROADMAP.md#milestone-directory) and [working rules](../../../PROJECT.md#working-rules) before starting. The [product references](../PRODUCT_REFERENCES.md) explain the evidence IDs.

## M5c.1 Typed tools and single approved action

Register typed tools, risk, timeout and cancellation. Execute one explicit application API or UIA action after revalidating target and showing the proposed effect. Verify the result. No global unrestricted input or unattended shell.

Start with opening a known app or [invoking a named control](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-implementinginvoke). Keep guide-only sessions free of actions. Automation may exercise Invoke only on a Buddy fixture.

- **Failure cases** — Target replaced, process exits after dispatch and duplicate approval.
- **Acceptance** — One approved action changes an owned fixture exactly once. Denied, stale and ambiguous requests change nothing. An unknown result stops for inspection.
- **Implementation** — [Approved actions](#approved-actions) · Evidence B1, B2 · high complexity, high reasoning

## M13.1 Bounded task execution and queue

Track a user-requested task with a step, time and call budget, pause for approval, show results, support cancellation and recovery. Include read-only research as a task type. No indefinite loops, recursive delegation or unapproved sending.

- **Failure cases** — Worker crash, repeated plan, quota and late completion.
- **Acceptance** — A three-step fixture completes within budget, a repeating model halts, and cancelling prevents all remaining dispatch. Restart reconciles uncertain operations.
- **Implementation** — [Agent tasks](#agent-tasks) · Evidence A1, B1 · high complexity, high reasoning

## M13.2 External agent monitoring and permission cards

Subscribe to documented agent events, show task/build progress, source identity and pending permission. Reflect decisions only where upstream supplies an authenticated approval interface. Monitoring grants no ability to start work. Default integration read-only.

- **Failure cases** — Spoofed producer, stale request, missed sequence and delayed deny.
- **Acceptance** — A fixture agent disconnects and reconnects without duplicating a task. A stale permission cannot be approved. Missing upstream approval support gives a link to its own UI.
- **Implementation** — [Agent tasks](#agent-tasks) · Evidence A2, C1, D1, D2 · moderate complexity, medium reasoning

## M13.3 Workspace-scoped coding tasks

Allow explicit project selection, read-only file context and proposed edits in a scoped workspace. Show diff, require approval for applying writes and verify result. No unrestricted shell, external publishing or implicit access to neighbouring projects.

- **Failure cases** — Symlink/reparse escape, conflicting edits, binary file and partial write.
- **Acceptance** — A task proposes a fixture edit and applies only the approved diff. Outside-root paths and changed base hashes are rejected. Cancel preserves originals.
- **Implementation** — [Agent tasks](#agent-tasks) · Evidence A1, A2 · high complexity, high reasoning

## M13.4 MCP connector

Negotiate capabilities with one allowlisted documented MCP server, validate tool schemas and route each action through Buddy’s grants and limits. No blanket trust in server announcements or auto-install.

- **Failure cases** — Protocol mismatch, tool list change, untrusted results and stale tokens.
- **Acceptance** — A mock read tool succeeds, a write requires a new grant, and removal immediately revokes all capabilities. Test malformed schemas and timeouts.
- **Implementation** — [Agent tasks](#agent-tasks) · Evidence A1 · high complexity, high reasoning

## Approved actions

**Proposed approach** — Typed native broker, documented application APIs and per-task grants.

Start in `src/core/{protocol.cpp,element_grounding.cpp}`, `src/app/app_controller.cpp`, `src/platform`.

- Verify the documented target API, privilege boundary and what constitutes confirmation of the effect.
- Revalidate principal, target, scope and expiry on dispatch. No replay of uncertain writes.
- Measure queue bounds, cancellation acknowledgement and deadline release.
- Unit-test policy decisions. Integrate a Buddy-owned target or mock adapter. Check for regressions in revocation, stale targets and cancellation.

## Agent tasks

**Proposed approach** — Bounded C++ task runner and optional out-of-process connectors.

Start in `src/providers/provider.h`, `src/app/app_controller.cpp`, `src/core/protocol.cpp`, `ui/js/main.js`.

- Verify the external protocol, cancellation semantics and supported version. Require an explicit grant for new scopes.
- Isolate connector identity, cap tool grants and redact event payloads.
- Measure cancellation, queue depth and resource return after worker exit.
- Unit-test task transitions. Integrate a fixture process and simulated progress. Check for regressions in crash, timeout, duplicate delivery and revoked grants.
