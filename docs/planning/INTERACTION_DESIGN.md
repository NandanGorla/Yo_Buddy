# The surfaces around a lesson

Draft for owner review. The important design test is whether a learner can keep working in an editor, see which thing Buddy means and interrupt when the explanation takes a wrong turn.

## Surface map

| Surface | Appears when | Interaction, focus and ownership |
|---|---|---|
| Main window | Explicit open, first-run setup, or a problem that requires configuration | Typed chat, transcript editing, source/destination review, history, memory and settings. Future agent management lives here. Full keyboard and screen-reader navigation. |
| Cursor companion and annotation overlay | Enabled and relevant to a voice or guided step | Passive feedback, one short caption, target ring/arrow/highlight. Click-through and no activation. Anchor screen marks to fresh target coordinates. Independently hide ring or captions. |
| Floating drawing canvas | User opens it, or a validated lesson is ready | Diagram, ink, selection, rotate, undo and local step navigation. An automatic reveal preserves the editor’s focus. Intentional keyboard or pointer use may focus it. Close/hide preserves current lesson. |
| Edge workbench | Shortcut, deliberate edge dwell or pin | Durable access to current lesson, selected object, replay, files, scratchpad, pins, activities and quick tools. Pinned workbench can coexist with the canvas. Both subscribe to one lesson state. |
| Island | Independently enabled | Summarises activity and exposes one relevant next action. Passive events do not seize focus. A compact shell can work with all models disconnected. Settings choose monitor/position, pointer activation and fullscreen policy. |
| Widgets / Deck | User installs or enables them separately | Limited projections of state. Desktop widgets use bounded views. Paired phone receives only granted classes of information and actions. |

## Wireframes to evaluate before building a new surface

These are interaction wireframes. Shape, opacity, type, motion curve and capsule styling remain open for the owner to explore. The vertical duplicate caption visible in the owner’s photograph is a regression fixture. Exercise it over a light editor, dark terminal, and at minimum width, with a long caption and 200% text size.

```text
Editor stays active                               Edge when pinned
┌──────────────────────────────┐                 ┌────────────────────┐
│ [selected Blueprint node]    │ ← one highlight │ Current lesson     │
│                              │                 │ 2 of 3   Pause     │
│      Floating drawing canvas │                 │ Previous    Next   │
│      ┌─────────────────────┐ │                 │ Pinned references  │
│      │ input → gate → out  │ │                 │ [selected asset]   │
│      │ [ink]  [undo]       │ │                 │ Scratchpad          │
│      └─────────────────────┘ │                 └────────────────────┘
└──────────────────────────────┘
```

```text
Candidate A — quiet status at the top        Candidate B — compact edge tab
   [Speaking   2/3   Pause]                    [Buddy • 2/3] │ editor
            ↓ explicit open                               ↓ shortcut
   [Current step           ]                 [Current step | activity list]
   [Pending permission    1]                 [Pending permission         1]
```

Use the same script for both candidates. Ask the user to identify what Buddy is doing, pause speech, return to a referenced object, find a pending permission and regain editor focus. Consider discoverability, blocked editor area, focus changes and accidental activations. Choose a visual treatment only after this and the renderer benchmark. Preserve the existing five theme presets. Use existing theme tokens for foreground, surface, accent, warning, focus and selection. Distinguish active, waiting and failed by text/icon as well as colour. Avoid persistent blur or background animation at idle. Prefer a short opacity/transform transition during explicit expansion, bypass it with reduced motion, and fall back to opaque high contrast. Red borders, glowing text and decorative animation should never compete with the drawing.

## Speech, drawing and interruptions

1. On press, acknowledge listening immediately. On release show transcribing, then an editable transcript in dictation mode or a submitted question in ask mode. Typed requests start at the question stage.
2. Append streaming text in the main window. Independently collect the first complete speakable clause and validated scene. If visuals are still preparing, indicate that state. A plan split over network chunks is never painted halfway through parsing.
3. For a narrated step, prepare one future step at most. Reveal its figure and emphasise its caption on actual playback-start feedback, then advance only on completion or a user control. Label the feedback source if it is only the first buffer handed to Windows. Benchmark audible output separately. In muted mode, show the scene immediately and advance manually. If voice times out, offer Read / Retry voice / Next and preserve the drawing.
4. A new question or Stop invalidates old speech, queued buffers, pending repairs and auto-advance by generation ID. Keep user ink separate from model layers. A follow-up refers to the selected object and scene revision. If the referent is ambiguous, ask the learner which one.
5. With no model connected, the canvas, ink, saved lessons and desktop tools remain useful. With no drawing available, keep the text and show a specific recoverable state. A malformed scene must never trigger an unrelated pointer demo.

## Island arbitration

| Priority, highest first | Activity and presentation | Exit and concurrency |
|---|---|---|
| 1 • needs a decision | Awaiting permission, identity/target change, blocking error. Show one identifiable task and explicit Review. | Durable pending item. Never auto-approve or disappear on a timer. DND/fullscreen can suppress the popup, but the workbench/tray must expose the request and the task must wait. |
| 2 • user is interacting | Listening, transcribing, speaking, teaching, active interruption. Give Stop/Pause an accessible location. | Bind to current operation. Manual open/expanded controls retain focus and content while other activity arrives. |
| 3 • requested work | Thinking, model loading, agent running, transfer or build in progress. Show the owner and a bounded progress indicator. | Coalesce updates per task. Expire on confirmed terminal event or mark stale when disconnected. |
| 4 • time-sensitive result | Timer due, task completed, failure of background activity or reminder. | Acknowledge, expire informational cards and retain applicable local history per policy. An error needing a decision moves to priority 1. |
| 5 • ambient or quiet | Media, running timer, battery, compact offline/muted and idle. Hover may peek, click or keyboard opens. | Never displace an approval. On hover exit return to compact unless pinned, focused or the pointer has moved into the expanded controls. |
| Policy overlays | DND, reduced motion and fullscreen suppression affect presentation at every priority. | Monitor change recomputes work area and scale. Restore the previous user-chosen visibility when fullscreen ends. Visibility never changes grants or the microphone state. |

For ties, keep the activity the user selected, then the oldest pending decision, then newest meaningful progress. Provide a count and an accessible activity list for simultaneous work. Esc collapses a transient surface before closing a pinned one. A keyboard-invoked view returns focus to its invoking control/window when allowed. On hover, use a dwell threshold and a forgiving exit delay, adjustable or disableable. On multi-monitor seams require an explicit hotkey or sufficient dwell, and suppress hover-open while the user drags unless they are intentionally dropping onto the shelf.

**Physical acceptance.** In a normal editor and a disposable Buddy fixture, start an unfamiliar lesson, type while the canvas appears, ask about one object, mute mid-sentence and replay. Repeat with Windows high contrast, reduced motion, enlarged text and keyboard only. Connect a second monitor at a different DPI, drag the canvas across, then disconnect it. Record focus, caption count, clipping and exact highlighted object. Independently trigger a timer, media change and pending permission while fullscreen and then DND are enabled. The user must be able to find the decision without a focus-stealing overlay.
