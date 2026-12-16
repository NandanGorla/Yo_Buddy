# Desktop utilities

Check [prerequisites](../RELEASE_ROADMAP.md#milestone-directory) and [working rules](../../../PROJECT.md#working-rules) before starting. The [product references](../PRODUCT_REFERENCES.md) explain the evidence IDs.

## M11.1 Media controls and artwork

Subscribe to GSMTC sessions, expose supported play/skip, cache bounded art and show lyrics only from an authorised source with timing metadata. No scraping or rehosting lyrics.

- **Failure cases** — Empty sessions, stale track ID, huge artwork and player exit.
- **Acceptance** — Two simulated players and one opted-in real player switch cleanly. Missing lyrics/art are omitted and disabled transport buttons never dispatch.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence C1, D1, E1 · moderate complexity, medium reasoning

## M11.2 Clipboard history and snippets

Opt-in local bounded history, pins, reusable text snippets, private-format filtering, clear and configurable expiry. No implicit AI memory or clipboard sync.

- **Failure cases** — Locked clipboard, huge entries, sensitive data without a marker and storage failure.
- **Acceptance** — Default-off reads zero clipboard payloads. A dummy secret marked private is skipped. Pin, expiry, clear and restart match displayed policy.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence B1, C1, D1, E1 · moderate complexity, medium reasoning

## M11.3 File shelf and safe previews

Drop references into a temporary or pinned shelf. Preview explicitly supported text and images using size limits and passive decoding. No destructive moves or shell preview extensions for arbitrary files.

- **Failure cases** — File disappearance, symlink target change, oversized or malformed image.
- **Acceptance** — Drop three fixture types. Supported files preview, unknown files show metadata, a moved file becomes unavailable and clearing the shelf preserves originals.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence C1, D1, E1 · moderate complexity, medium reasoning

## M11.4 Notes and scratchpad

Provide a quick local scratchpad and explicitly saved notes with atomic writes and keyboard access. No account, sync or implicit model indexing.

- **Failure cases** — Write denied, simultaneous edits and invalid UTF-8 import.
- **Acceptance** — Edit and reopen a Unicode note offline. Simulate interruption during save and recover the last complete version.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence C1, E1 · moderate complexity, medium reasoning

## M11.5 Quick launcher

Discover installed apps via documented shell APIs, rank locally and launch a user-selected entry or named Settings page. No model-generated command lines or arbitrary command execution.

- **Failure cases** — Uninstalled app, duplicate label, invalid URI and launch failure.
- **Acceptance** — Keyboard search finds three fixture entries. One explicit selection launches the allowed owned fixture exactly once.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence B1, B2, D1, E1 · moderate complexity, medium reasoning

## M11.6 System audio and display controls

Control a selected audio endpoint. Use supported brightness APIs where available and link to Settings for unsupported displays, Bluetooth and Wi-Fi. No drivers, admin prompts or undocumented radio switches.

- **Failure cases** — Endpoint unplugged, external monitor unsupported and access denied.
- **Acceptance** — Fake adapters cover volume, mute, brightness and unavailable buttons. Owner validates on a chosen device and restores its starting setting.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence B2, C1, D1, E1 · moderate complexity, medium reasoning

## M11.7 Timers, stopwatch and focus

Use a monotonic clock for elapsed time and persisted deadlines for resumable timers. Offer optional focus suppression. No OS-wide DND changes.

- **Failure cases** — Clock moved, restart, timer cancelled while expiring and notifications disabled.
- **Acceptance** — Pause/resume and a sleep/wake fixture preserve elapsed time. Completion fires once. Focus leaves pending approvals reachable.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence B1, C1, D1 · moderate complexity, medium reasoning

## M11.8 Reminders and to-dos

Create, edit, cancel and complete local tasks with explicit due dates and reminders. Show missed notifications in the workbench. Defer generic automation execution.

- **Failure cases** — Invalid local time, dismissed OS notice and duplicate wake.
- **Acceptance** — A changed due time fires once, a cancelled item never fires and a missed item is visible after restart. Repeat around a DST boundary.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence B1, C1, D1, E1 · moderate complexity, medium reasoning

## M11.9 Read-only calendars

Import a local ICS fixture first. Add explicitly selected secured feeds with provenance and removal. Defer external calendar writes and cloud account backup.

- **Failure cases** — Expired credentials, malformed feed, offline and untrusted URLs.
- **Acceptance** — Recurring fixture events and DST exceptions display exactly once. Disconnect removes cached events and stops fetches.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence B1, C1 · moderate complexity, medium reasoning

## M11.10 Resource and battery monitor

Sample documented CPU, RAM, GPU and power counters on demand. Distinguish unsupported temperature sensors and per-adapter data. No kernel driver or continuous high-rate hidden sampling.

- **Failure cases** — Counter unavailable, GPU reset, permission denied and battery absent.
- **Acceptance** — Show available metrics on battery and AC via fixtures. Hide the panel and verify sampling falls to the agreed idle rate.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence C1, D1, D2, E1 · moderate complexity, medium reasoning

## M11.11 Privacy and desktop activity indicators

Report Buddy’s own capture/mic/share, downloads and declared build progress first. Accept external activity only from documented opted-in sources. Do not claim global microphone/camera surveillance or ingest all notifications by default.

- **Failure cases** — Lost end event, privacy access denied and stale download progress.
- **Acceptance** — Start/end each fixture activity and reconcile after disconnect. Unsupported system-wide data is labelled unknown. No notification content stored by default.
- **Implementation** — [Windows utilities](#windows-utilities) · Evidence C1, D1 · moderate complexity, medium reasoning

## Windows utilities

**Proposed approach** — Small typed C++ Windows adapter and shared workbench UI.

Start in `src/app/app_controller.cpp`, `src/core/{protocol.cpp,settings.cpp}`, `src/platform`, `ui/js/main.js`.

- Verify the specific Windows API or file format against primary documentation on the supported OS. Record missing capabilities.
- Handle local data by purpose. Grant access only to the selected data or device.
- Measure cost when hidden, bound subscriptions and storage, release on disable.
- Unit-test domain rules with a fake source. Integrate a Buddy-owned fixture. Check for regressions in model-disconnected operation and repeated enable/disable.
