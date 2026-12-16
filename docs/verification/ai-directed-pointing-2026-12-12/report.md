# AI-directed pointing verification — 2026-12-12

## Implementation and automated coverage

Indirect natural navigation requests now go through a bounded text-only intent decision on the configured provider before control discovery. The entire utterance is preserved. Only a valid `pointing` decision proceeds to the existing observation and candidate-selection path; a `chat` decision resumes ordinary chat. Screen-derived controls are not sent in the intent request. Explicit locator phrases, including “Where, where is Obsidian?”, bypass intent classification and go directly to selection. `/point` remains unchanged.

Fake-transport tests cover the documented indirect notes request, a different navigation paraphrase and an ordinary-chat near miss through both typed and completed voice-transcript routes, using Local and Anthropic provider configurations. They check request contents, no control metadata in preflight, one `chat.started` before the first chat delta, ordinary-chat completion, no premature control discovery, invalid-response handling and cancellation. The cloud-provider tests are fixtures; no screen data or test request was sent to a cloud service.

| Configuration | Focused `[pointing],[controller]` | Full standard suite |
| --- | --- | --- |
| Debug | 63 cases, 702 assertions passed | 308 cases, 9,738 assertions passed |
| Release | 63 cases, 702 assertions passed | 308 cases, 9,735 assertions passed |

Both configurations were rebuilt from the same final source. Standard suites exclude Catch2 opt-in tests prefixed with `.`.

## Live local Gemma prompt check

Used the configured Gemma 4 12B Q4_0 Hugging Face snapshot and llama.cpp b12024 CUDA server. The 6,975,879,296-byte model blob and 175,115,616-byte projector blob were local symlink targets. A temporary `--offline` server bound only to `127.0.0.1` on an ephemeral port with CUDA0, all layers offloaded, context 8192, one slot and reasoning disabled. The server was started for this check and stopped in its cleanup path. Six successful loopback completion requests used synthetic control metadata only.

The intent prompt was the current production text-only prompt. The selection probes used the current production selection prompt, candidate shape and JSON schema. The explicit locator did not receive an intent request. For the indirect request, selection was exercised after Gemma returned the valid `pointing` intent. An additional Start/Search-only selection was an isolated probe, not an extra request in the normal app flow.

| Probe | Model result | Completion tokens | Latency |
| --- | --- | ---: | ---: |
| Explicit “Where, where is Obsidian?”; Start, Search, Obsidian candidates | `point`, ID 3, “Obsidian app icon” | 24 | 2,973 ms |
| Indirect “I'd like to get back to my notes in Obsidian.” intent | `pointing` | 7 | 946 ms |
| Same indirect utterance; Start, Search, Obsidian candidates | `point`, ID 3, “Obsidian” | 22 | 2,150 ms |
| Same indirect utterance; only Start and Search | `point`, ID 2, “Search for Obsidian” | 24 | 2,414 ms |
| Ordinary-chat near miss “I'd like to know what Obsidian is used for.” intent | `chat` | 7 | 805 ms |
| “Where is Obsidian?”; unrelated Settings, Network and Clock candidates | `none`, “I couldn't find a direct shortcut or control for Obsidian in the list provided.” | 31 | 1,903 ms |

The six standalone model requests comprise one explicit selection, one indirect intent plus two selection probes (one direct and one isolated intermediate), one chat-intent decision, and one isolated absent-target selection. In the actual application flow, an explicit locator takes one model call; an indirect navigation request takes an intent call and then one selection call only if the intent is validly `pointing`; the near miss takes an intent call and resumes normal chat. Fake-transport controller cases verify those continuation and UI-event paths. The live near-miss probe tested classification only; it did not send a follow-up chat request.

These are real local model responses to the current prompts, but the control IDs and labels were synthetic. They do not measure app enumeration, UIA/Explorer candidate quality, a live screen, overlay painting or end-to-end app latency.

## Desktop and physical acceptance still open

The opt-in `[.pointing-desktop]` fixture was attempted with production foreground checks intact and did not pass. In `pointing rejects obscured targets and mid-flight policy changes`, the initial wait for the first model request timed out. That wait originally pumped only the harness queue; it now also pumps native Win32 messages, matching the later cancellation wait and other desktop fixtures. The failure remained, so the narrow test-harness change did not resolve the foreground loss. `spoken pointing selects a native control while the same app keeps focus` failed subsequent selection, provider and typed assertions after observing “The active window changed.” A bounded HWND/PID-only probe saw “external window” and “another fixture-owned window” transitions, but never the expected fixture HWND. No production focus guard was weakened.

The separate opt-in `[.pointing-taskbar]` fixture was tried with `BUDDY_TASKBAR_TEST_TARGET=Obsidian`, then with the running Discord app as a limited fallback. Neither exposed supported Explorer taskbar controls: the controller returned “Buddy couldn't read any supported controls on screen,” no model request or ring callback occurred, and the fixture failed at its main-thread `pointed_bar` assertion. Its transport callback no longer uses Catch2 `REQUIRE` on the worker thread when a requested ID is absent; it supplies a safe no-target response and reports the missing candidate on the test thread. These attempts do not verify a real taskbar ring position.

Consequently, no actual desktop target or taskbar icon was verified or pointed to in this run. Physical focus and cursor preservation, rendered ring position, Obsidian present/absent on the real taskbar, the normal voice hotkey and physical microphone remain separate manual acceptance checks. Controller voice tests use supplied transcripts, not microphone audio.
