# Buddy release roadmap

The owner approved the full project on 6 December 2026. Mentor is the first release. [Status](../../STATUS.md) records implementation and evidence. This roadmap owns the sequence, prerequisites and release criteria.

**Next up is M4.1 capture isolation, followed by M5a.1 Circle to Ask and M5a.2 verified guidance.** The [Clicky comparison](CLICKY_COMPARISON.md) explains this order. M1.6 can run independently.

[Release gates](#dependencies-and-release-gates) · [All milestones](#milestone-directory) · [Assign or resume work](#assign-or-resume-work)

## Mentor implementation order

### M4.1 Capture isolation

Keep Window as the default. Verify the panel, main window, captions and overlay are absent from a full monitor capture. If isolation fails, withhold that capture and offer a window-only retry. Capture and encode on a cancellable worker. Only the current request can publish a preview.

Bind the reviewed pixels, model, endpoint, draft and approval to one send. Pass the [capture and display checks](../../TESTING.md#capture-isolation-and-region-checks) before region selection. Report simulated and physical results separately.

### M5a.1 Circle to Ask

Mark a region within the chosen window by pointer or keyboard. Review the crop and destination, then discard it or attach it to one question. Voice must explicitly target the selection. A different draft's attachment stays separate.

Retain window and display identity, physical crop bounds, encoded dimensions, DPI, observation time and layout revision. Reuse the crop transform. Invalidate the selection on window, layout or destination changes. Verify exact outbound pixels and both drag directions with the [region checks](../../TESTING.md#capture-isolation-and-region-checks).

### M5a.2 One verified step

Start with UI Automation. Evaluate Windows.Media.Ocr for consented text regions and vision for icons, graphs and other non-text content. Assign IDs once per merged observation. Offer the model only permitted candidates. Recheck identity and geometry before painting. If a target disappears, clear the cue and offer a clarification or manual alternative.

Show a single captioned or spoken step. Observe completion through UI Automation events, approved image changes or manual Next. Reobserve before another step. Preserve Stop, editor focus and the physical cursor. Pass three owned fixtures including an empty accessibility tree, then run the [real-app accuracy checks](../../TESTING.md#m5a--grounding-and-guidance).

### M1.6 Shell and provider checks

Complete the [shell](../../TESTING.md#m1-and-m15--application-and-companion-shell) and [provider](../../TESTING.md#m2-and-m2b--providers) checks. Separate mock-origin results from live account tests.

### M3.1 Narration and interruption

**On hold.** Resume before accepting narrated lessons. Test early speech on complete sentences for ordinary answers. Only validated steps drive diagrams. Keep audio, captions and steps aligned. Run the [voice checks](../../TESTING.md#m3--voice) for latency, interruption and queued questions.

### M3.2 Editable dictation

**Optional for a later update.** Normal voice questions go directly to the assistant. An opt-in draft would let users correct names or code identifiers before submitting or discarding. No milestone depends on this mode.

### M6 and M9.1 Lesson checks

Keep the [M2.1 regression suite](../../TESTING.md#m21-live-local-drawing-gate) and [lesson checks](../../TESTING.md#m6--mentor-drawings-and-visuals-sandbox) alongside these milestones.

- **M6.1** Check five unseen 2D lessons across three subjects. Measure geometry, narration order, label fit at minimum panel size and token use for prepared drawings with validated parameters.
- **M6.2** Test a tilted prism and two objects from three angles. Check connected edges, labels, local and world axes, rotation and reset. Keep [native projection](https://learn.microsoft.com/en-us/windows/win32/api/directxmath/nf-directxmath-xmvector3project) unless interaction tests justify evaluating [OrbitControls](https://threejs.org/docs/#examples/en/controls/OrbitControls).
- **M6.3** Use stable object IDs for follow-ups. Clarify stale references and preserve unrelated objects. Save explicitly, reopen offline and replay without another model call.
- **M6.4** Test two bounded interactive examples with offline return to the lesson. Reject undeclared operations, URLs and host requests. For SVG, Mermaid, KaTeX or HTML/JS experiments, validate content and isolate scripts in a sandbox without same-origin access. Enforce a network-free CSP and report runtime failures to the host. Pin local libraries and measure added size. Isolate rendering in a separate WebView2 instance if a loop can freeze chat.
- **M9.1** Match by process and title. Use a short app knowledge base, an available integration, then UI Automation and approved screen context. For Rider and PyCharm start with pasted code or selected regions. For Unreal include how `UPROPERTY` and `UFUNCTION` relate to Blueprints. Verify one task per app, offer manual alternatives and clear stale context when the app or project changes.

## Dependencies and release gates

```mermaid
flowchart LR
  Local["M2 and M2b · configured providers"] --> G["M2.1 · real general drawings"]
  Shell["M1 and M1.5 · shell"] --> V["M1.6 · shell/provider acceptance"]
  Voice["M3 base"] --> Audio["M3.1 · narration and interruption"]
  Voice -.-> Dictation["M3.2 · optional editable draft"]
  Cap["M4 base"] --> DPI["M4.1 · consent, focus and DPI"]
  DPI --> Guide["M5a.1–2 · region to verified step"]
  G --> Lesson["M6.1–4 · narrated diagrams and interaction"]
  Audio --> Lesson
  Guide --> Profiles["M9.1 · app profiles"]
  Lesson --> Profiles
  Shell --> Events["M8.1 · typed activities"]
  Events --> Desktop["M8.2–3 · island and workbench"]
  DPI --> Desktop
  Lesson --> Desktop
  Desktop --> Utilities["M11 · offline utilities"]
  G --> Routing["M7 · routing and budgets"]
  V --> Routing
  Routing --> Recall["M12 · controlled memory and retrieval"]
  Guide --> Actions["M5c.1 · one approved action"]
  Actions --> Agent["M13 · bounded agents and connectors"]
  Routing --> Agent
  Events --> Agent
  Actions --> Automation["M14 · routines and SDK"]
  Utilities --> Automation
  Agent --> Advanced["M15 · optional advanced features"]
  Automation --> Advanced
```

The diagram summarizes the release families. The [directory](#milestone-directory) gives exact prerequisites. M10 packaging applies to every release. A utility can ship once its own UI and event path are available. External monitoring can ship read-only before local agent execution.

| Candidate release | Usable outcome | Ship gate and exclusions |
|---|---|---|
| Buddy Mentor | Ask normally, point to a selected region, see and hear an accurate general drawing, navigate or interrupt a lesson while working. | M1.6, M2.1, M3.1, M4.1, M5a.1–2, M6.1–3 and M10 checks for shipped features. M3.2, M6.4 and M9.1 can follow as Mentor updates. Verify real local model, natural pacing, grounding, mute/Stop, focus and capture privacy. |
| Buddy Desktop | Optional island and edge workbench, offline replay, pins, notes and useful deterministic controls. | M8.1–3 plus individually accepted M11 utilities. Release a small first set, e.g. timer, notes and file shelf, and add others one at a time. Verify offline, keyboard, resource return, fullscreen and mixed DPI. |
| Buddy Intelligence | Understandable model selection, controlled spending, searchable user-owned memory and project-scoped context. | M7.1–2, M12.1–2, plus migration/export/deletion, private mode and local-only checks. User-managed inference remains standard. |
| Buddy Agent | Verified single actions, bounded task queue, explicit permissions, visible progress and cancellation. | M5c.1 and applicable M13 increments. Launch/observe/approve have distinct capabilities. Real targets require owner acceptance. |
| Buddy Automation | Explicit routines and an optional, versioned extension surface. | M14.1 and independently verified M14.2–5. Routines can ship before third-party code. Require a real isolation gate before releasing script hosting. |
| Buddy Advanced | Separately enabled mobile, streaming, gaming and appearance extensions. | Individual M15 increments with platform-specific approval. A feasibility result of “defer” is valid for wallpaper/taskbar changes. Keep the stable desktop install usable alone. |

## Milestone directory

Base IDs refer to the [existing implementation](../../STATUS.md#milestones). Each row links to its detailed brief, acceptance check or result. Keep prerequisites here when the sequence changes.

| Stage | Milestone and checks | Prerequisites |
|---|---|---|
| 1 · Stabilise what exists | [M2.1 General drawing on a real local model](../verification/m2.1/2026-12-15/report.md) | M2 |
| 1 · Stabilise what exists | [M1.6 Shell and provider acceptance](#m16-shell-and-provider-checks) | M1, M1.5, M2b |
| 1 · Stabilise what exists | [M3.1 Natural narration and interruption](#m31-narration-and-interruption) | M3-base |
| 1 · Stabilise what exists | [M4.1 Capture, focus and mixed DPI](#m41-capture-isolation) | M4-base |
| 2 · Complete the mentor | [M5a.1 Circle to Ask](#m5a1-circle-to-ask) | M4.1 |
| 2 · Complete the mentor | [M5a.2 Ground and guide one step](#m5a2-one-verified-step) | M5a.1 |
| 2 · Complete the mentor | [M6.1 Narrated general 2D lessons](#m6-and-m91-lesson-checks) | M2.1, M3.1 |
| 2 · Complete the mentor | [M6.2 Rotatable 3D lessons](#m6-and-m91-lesson-checks) | M6.1 |
| 2 · Complete the mentor | [M6.3 Follow up, save and replay](#m6-and-m91-lesson-checks) | M6.1 |
| 2 · Complete the mentor | [M6.4 Interactive teaching examples](#m6-and-m91-lesson-checks) | M6.1 |
| 2 · Complete the mentor | [M9.1 Application-aware tutoring](#m6-and-m91-lesson-checks) | M5a.2, M6.1 |
| 3 · Island and workbench | [M8.1 Typed activities and arbitration](milestones/03_SURFACES.md#m81-typed-activities-and-arbitration) | M1.5 |
| 3 · Island and workbench | [M8.2 Island prototype and accessible shell](milestones/03_SURFACES.md#m82-island-prototype-and-accessible-shell) | M8.1, M4.1 |
| 3 · Island and workbench | [M8.3 Edge workbench and onboarding](milestones/03_SURFACES.md#m83-edge-workbench-and-onboarding) | M8.1, M6.3 |
| 4 · Independent desktop utilities | [M11.1 Media controls and artwork](milestones/04_UTILITIES.md#m111-media-controls-and-artwork) | M8.1 |
| 4 · Independent desktop utilities | [M11.2 Clipboard history and snippets](milestones/04_UTILITIES.md#m112-clipboard-history-and-snippets) | M8.3 |
| 4 · Independent desktop utilities | [M11.3 File shelf and safe previews](milestones/04_UTILITIES.md#m113-file-shelf-and-safe-previews) | M8.3 |
| 4 · Independent desktop utilities | [M11.4 Notes and scratchpad](milestones/04_UTILITIES.md#m114-notes-and-scratchpad) | M8.3 |
| 4 · Independent desktop utilities | [M11.5 Quick launcher](milestones/04_UTILITIES.md#m115-quick-launcher) | M8.3 |
| 4 · Independent desktop utilities | [M11.6 System audio and display controls](milestones/04_UTILITIES.md#m116-system-audio-and-display-controls) | M8.1 |
| 4 · Independent desktop utilities | [M11.7 Timers, stopwatch and focus](milestones/04_UTILITIES.md#m117-timers-stopwatch-and-focus) | M8.1 |
| 4 · Independent desktop utilities | [M11.8 Reminders and to-dos](milestones/04_UTILITIES.md#m118-reminders-and-to-dos) | M8.3 |
| 4 · Independent desktop utilities | [M11.9 Read-only calendars](milestones/04_UTILITIES.md#m119-read-only-calendars) | M11.8 |
| 4 · Independent desktop utilities | [M11.10 Resource and battery monitor](milestones/04_UTILITIES.md#m1110-resource-and-battery-monitor) | M8.1 |
| 4 · Independent desktop utilities | [M11.11 Privacy and desktop activity indicators](milestones/04_UTILITIES.md#m1111-privacy-and-desktop-activity-indicators) | M8.1 |
| 5 · Intelligence and memory | [M7.1 Capability-aware model routing](milestones/05_INTELLIGENCE.md#m71-capability-aware-model-routing) | M2.1, M1.6 |
| 5 · Intelligence and memory | [M7.2 Context, cost and escalation](milestones/05_INTELLIGENCE.md#m72-context-cost-and-escalation) | M7.1 |
| 5 · Intelligence and memory | [M12.1 Private history and memory controls](milestones/05_INTELLIGENCE.md#m121-private-history-and-memory-controls) | M1.6 |
| 5 · Intelligence and memory | [M12.2 Scoped search and retrieval](milestones/05_INTELLIGENCE.md#m122-scoped-search-and-retrieval) | M12.1, M7.2 |
| 6 · Actions and agents | [M5c.1 Typed tools and single approved action](milestones/06_ACTIONS.md#m5c1-typed-tools-and-single-approved-action) | M5a.2 |
| 6 · Actions and agents | [M13.1 Bounded task execution and queue](milestones/06_ACTIONS.md#m131-bounded-task-execution-and-queue) | M5c.1, M7.2, M8.1 |
| 6 · Actions and agents | [M13.2 External agent monitoring and permission cards](milestones/06_ACTIONS.md#m132-external-agent-monitoring-and-permission-cards) | M8.1 |
| 6 · Actions and agents | [M13.3 Workspace-scoped coding tasks](milestones/06_ACTIONS.md#m133-workspace-scoped-coding-tasks) | M13.1 |
| 6 · Actions and agents | [M13.4 MCP connector](milestones/06_ACTIONS.md#m134-mcp-connector) | M5c.1, M13.1 |
| 7 · Automation and extensibility | [M14.1 User-configured routines and triggers](milestones/07_EXTENSIONS.md#m141-user-configured-routines-and-triggers) | M11.8, M5c.1 |
| 7 · Automation and extensibility | [M14.2 Opt-in suggestions and app integrations](milestones/07_EXTENSIONS.md#m142-opt-in-suggestions-and-app-integrations) | M14.1, M12.1 |
| 7 · Automation and extensibility | [M14.3 Versioned local activity API](milestones/07_EXTENSIONS.md#m143-versioned-local-activity-api) | M8.1 |
| 7 · Automation and extensibility | [M14.4 Isolated plugin SDK and script activities](milestones/07_EXTENSIONS.md#m144-isolated-plugin-sdk-and-script-activities) | M14.3, M5c.1 |
| 7 · Automation and extensibility | [M14.5 Declarative desktop widgets](milestones/07_EXTENSIONS.md#m145-declarative-desktop-widgets) | M14.3, M8.2 |
| 8 · Advanced opt-in experiments | [M15.1 Deck pairing and revocation](milestones/08_ADVANCED.md#m151-deck-pairing-and-revocation) | M14.3 |
| 8 · Advanced opt-in experiments | [M15.2 Remote status, conversation and approvals](milestones/08_ADVANCED.md#m152-remote-status-conversation-and-approvals) | M15.1, M13.2, M7.1 |
| 8 · Advanced opt-in experiments | [M15.3 Wireless file transfer](milestones/08_ADVANCED.md#m153-wireless-file-transfer) | M15.1 |
| 8 · Advanced opt-in experiments | [M15.4 Phone remote controls](milestones/08_ADVANCED.md#m154-phone-remote-controls) | M15.1, M5c.1, M11.1, M11.5 |
| 8 · Advanced opt-in experiments | [M15.5 Gaming suppression and performance view](milestones/08_ADVANCED.md#m155-gaming-suppression-and-performance-view) | M8.2, M11.10 |
| 8 · Advanced opt-in experiments | [M15.6 Streaming controls](milestones/08_ADVANCED.md#m156-streaming-controls) | M5c.1, M8.1 |
| 8 · Advanced opt-in experiments | [M15.7 Appearance, effects and optional progression](milestones/08_ADVANCED.md#m157-appearance-effects-and-optional-progression) | M8.2 |
| 8 · Advanced opt-in experiments | [M15.8 Live wallpapers experiment](milestones/08_ADVANCED.md#m158-live-wallpapers-experiment) | M15.5 |
| 8 · Advanced opt-in experiments | [M15.9 Taskbar alternatives feasibility](milestones/08_ADVANCED.md#m159-taskbar-alternatives-feasibility) | M8.3 |
| 9 · Release engineering | [M10.1 Packaging and clean upgrades](milestones/09_RELEASE.md#m101-packaging-and-clean-upgrades) | M1.6, M3.1, M4.1 |
| 9 · Release engineering | [M10.2 Release qualification](milestones/09_RELEASE.md#m102-release-qualification) | M10.1 |
| Optional · Later update | [M3.2 Editable dictation](#m32-editable-dictation) | M3-base |
| Optional · Deferred by owner or pending need | [M5b Direct IDE context plugin](milestones/10_DEFERRED.md#m5b-direct-ide-context-plugin) | M9.1 |
| Optional · Deferred by owner or pending need | [M7.3 Managed chat runtime feasibility](milestones/10_DEFERRED.md#m73-managed-chat-runtime-feasibility) | M7.1 |

## Assign or resume work

Use the same handoff for any row. Replace `[ID]` and include any outstanding failures.

```text
Work on [ID] in docs/planning/RELEASE_ROADMAP.md. Read PROJECT.md and STATUS.md.
Follow the linked brief, implementation notes and relevant tests. Check prerequisites
against the current diff. Resume from existing evidence and report any blockers.
Apply the working rules in PROJECT.md and stop at this milestone.
```

Use separate states **planned**, **in progress**, **implementation complete**, **automatically verified**, **manual verification pending**, **accepted**, **blocked** and **deferred**. Automatic and physical evidence can apply to different paths in the same milestone. Record the build and input beside each outcome. Only the owner accepts, commits, tags or releases.

**Later decisions** cover capsule/renderer after comparison, optional recognition downloads, any paid live tests, persistent data defaults, external-action permission scopes, third-party worker isolation, mobile platform, shell experiments, runtime management and signing/distribution. Record each decision with its release check.
