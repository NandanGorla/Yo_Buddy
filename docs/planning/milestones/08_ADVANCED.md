# Optional experiments

Check [prerequisites](../RELEASE_ROADMAP.md#milestone-directory) and [working rules](../../../PROJECT.md#working-rules) before starting. The [product references](../PRODUCT_REFERENCES.md) explain the evidence IDs. All experiments here require separate approval.

## M15.1 Deck pairing and revocation

Prototype one mobile platform with user-approved short-lived pairing, per-device keys, mutual authentication and revoke. Choose native versus cross-platform after device testing. No remote commands, public cloud relay or automatic LAN listener.

- **Failure cases** — Certificate/key mismatch, phone loss and stale invite.
- **Acceptance** — On a private test network pair one device in person. An unknown, replayed or revoked client receives no data after restart. Disabled mode exposes zero listeners.
- **Implementation** — [Device pairing](#device-pairing) · Evidence D1 · high complexity, high reasoning

## M15.2 Remote status, conversation and approvals

Offer separately scoped read-only task notifications, stats and explicitly submitted chat/voice. Remote approvals require displayed task identity, unlock and fresh one-use binding. No remote input, blanket approvals or implicit cloud audio.

- **Failure cases** — Locked phone/desktop, changed task, duplicate response and network loss.
- **Acceptance** — A read-only device cannot approve. A properly authorised device can answer one matching unexpired request exactly once. Revocation stops in-flight delivery.
- **Implementation** — [Device pairing](#device-pairing) · Evidence D1, A1 · high complexity, high reasoning

## M15.3 Wireless file transfer

Require sender/receiver confirmation, destination choice, byte quota and integrity verification. Keep partial files quarantined in a selected folder. No automatic execution or overwrite.

- **Failure cases** — Disk full, cancellation, hash mismatch and remote disconnect.
- **Acceptance** — Transfer a fixture, interrupt another and verify final checksums. Reject path traversal, name conflicts and revoked sessions without touching existing files.
- **Implementation** — [Device pairing](#device-pairing) · Evidence D1, E1 · moderate complexity, medium reasoning

## M15.4 Phone remote controls

Independently enable media, app launch, shortcuts and a time-limited trackpad/keyboard session with a visible local stop. Route through the broker. No elevation, locked desktop input or permanent remote keyboard.

- **Failure cases** — Focus change, revocation, reconnect replay and target elevation.
- **Acceptance** — A paired scoped device operates an owned target. Local stop and timeout prevent subsequent input. Read-only devices cannot launch apps or send keys.
- **Implementation** — [Device pairing](#device-pairing) · Evidence D1 · high complexity, high reasoning

## M15.5 Gaming suppression and performance view

Detect fullscreen conservatively, suspend animations/sampling and offer manual game mode. Evaluate an optional non-invasive performance card on a test app. No injection, game control, drivers or anti-cheat interaction.

- **Failure cases** — Exclusive mode not detectable, borderless app and monitor switch.
- **Acceptance** — Entering fullscreen suppresses surfaces without stealing focus. Returning restores prior state. Measure before/after CPU and frame pacing.
- **Implementation** — [Windows utilities](04_UTILITIES.md#windows-utilities) · Evidence D1, B2 · moderate complexity, medium reasoning

## M15.6 Streaming controls

Use a documented opt-in OBS connection to show status first, then separately authorise scene changes or start/stop. No microphone, stream keys or recording capture by default.

- **Failure cases** — Credentials revoked, stream already live and ambiguous result.
- **Acceptance** — A fixture reports live state and performs one approved scene change. Remote disconnect shows unknown. A cancelled start never dispatches.
- **Implementation** — [Approved actions](06_ACTIONS.md#approved-actions) · Evidence D1 · moderate complexity, medium reasoning

## M15.7 Appearance, effects and optional progression

Provide original companion appearance, optional manual personality, local cosmetic progress and optional low-cost effects. Offer independent switches. No reward for sharing private context or requiring cloud usage.

- **Failure cases** — Effect unsupported, reset preferences and opaque fallback.
- **Acceptance** — Switch appearance, high contrast and reduced motion with all activity types visible. Disable progression and verify no counters advance.
- **Implementation** — [Windows surfaces](03_SURFACES.md#windows-surfaces) · Evidence B1, D1 · moderate complexity, medium reasoning

## M15.8 Live wallpapers experiment

Deferred experiment. In a disposable profile evaluate documented wallpaper options, static fallback, battery/fullscreen pauses and stop/restoration. Require approval to proceed beyond feasibility. No unsupported Explorer embedding or host patches.

- **Failure cases** — Explorer restart, codec error, battery saver and removed monitor.
- **Acceptance** — Record supported OS versions, idle GPU and exact restoration after crash. If only unsupported approaches succeed, close as deferred with evidence.
- **Implementation** — [Windows surfaces](03_SURFACES.md#windows-surfaces) · Evidence D1, B2 · high complexity, high reasoning

## M15.9 Taskbar alternatives feasibility

Deferred experiment. Assess an auxiliary accessible launcher/task strip in a disposable VM and document what supported APIs permit. Recommend any wider shell replacement independently. Retain stock Explorer. Replacing the system shell needs a separate explicit decision and recovery plan.

- **Failure cases** — Explorer restart, lost keyboard focus, policy-managed PC and failed restore.
- **Acceptance** — Stock taskbar stays available and functional after install, crash and uninstall of a fixture strip. Document unsupported parity features.
- **Implementation** — [Windows surfaces](03_SURFACES.md#windows-surfaces) · Evidence D1 · high complexity, high reasoning

## Device pairing

**Proposed approach** — Optional authenticated LAN service, platform keystores and capability broker.

Start in `src/core/protocol.cpp`, `src/platform/credential_store.cpp`, `src/app/app_controller.cpp`.

- Verify platform keystore, transport authentication and onboarding on a physical test device. Verify licensing and distribution for both endpoints.
- Explicit paired principal and scopes, authenticated encryption, TTL, revocation, locked-session policy.
- Measure reconnect latency, queue size and zero listeners while disabled.
- Unit-test pairing/session rules. Integrate two disposable endpoints. Check for regressions in revocation, network loss, replay and expired messages.
