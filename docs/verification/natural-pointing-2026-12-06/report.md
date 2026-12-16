# Natural pointing verification — 2026-12-06

Windows 11, Buddy’s native controller and layered overlay. “New Chat” was a focused native button in an isolated fixture window. Obsidian and Clock were the real Windows taskbar controls. The taskbar was kept visible during the audit, then its auto-hide state was restored. Typed input entered the same chat.send handler as Buddy's composer, without automating the WebView. Spoken input was a synthetic WAV through Buddy’s managed Whisper Base; this did not test the physical mic or hotkey.

## Before the implementation change

The actual local backend was Gemma 4 12B Q4_0 (google/gemma-4-12B-it-qat-q4_0-gguf:Q4_0), confirmed in the HTTP 200 stream. There was one Gemma chat-completions call for every case.

| Request | Input | Interpretation | First useful visible feedback |
| --- | --- | --- | --- |
| Where is the new chat? | Typed | General chat | Immediate chat-start event; no text or pointing at 5 s; cancelled |
| Where is the new chat? | Spoken | General chat | None at 5 s after transcription (~6.06 s total); cancelled |
| Point to Obsidian | Typed | General chat | Immediate chat-start event; no text or pointing at 5 s; cancelled |
| Point to Obsidian | Spoken | Active-window model selection; did not inspect taskbar | “Couldn't point” at 4.906 s |
| Point to clock on screen | Typed | General chat | Immediate chat-start event; no text or pointing at 5 s; cancelled |
| Point to clock on screen | Spoken | Active-window model selection; did not inspect taskbar | “Couldn't point” at 4.296 s |

The silent wait was not microphone capture: Whisper returned in 1.04–1.07 s. For general chat the server streamed chunks but none became visible answer text within the probe. For spoken pointing Buddy waited for the model's selection before there was a cursor cue. The baseline was run before editing product code.

## After the implementation change

Measured from typed submission or delivery of a completed WAV. First cue is the cursor's “Looking”; result is the application overlay's pointing or failure callback, not a physical-mic latency or an animation-settling measurement.

| Request | Mode | Interpreted as | First cue | Result |
| --- | --- | --- | ---: | ---: |
| Where is the new chat? | Typed | Active app: New Chat | 18 ms | 1368 ms |
| Where is the new chat? | Spoken | Active app: New Chat | 1029 ms | 2372 ms |
| Point to Obsidian | Typed | Taskbar: pinned Obsidian | 3 ms | 739 ms |
| Point to Obsidian | Spoken | Taskbar: pinned Obsidian | 1014 ms | 1687 ms |
| Point to clock on screen | Typed | Taskbar: Clock | 4 ms | 704 ms |
| Point to clock on screen | Spoken | Taskbar: Clock | 1028 ms | 1683 ms |
| Point to nonexistent violet lighthouse | Typed | No visible unique match | 3 ms | 623 ms |
| Point to nonexistent violet lighthouse | Spoken | No visible unique match | 1055 ms | 1686 ms |

No chat, reasoning, or vision model was called for any of the eight cases. Whisper Base was used only for spoken input. The absent target produced “Can't find it,” requested spoken feedback, and did not point. Both the foreground window and focused button stayed the same. A stationary-pointer rerun confirmed the physical pointer coordinates were identical before and after all eight cases (130 assertions passed). Earlier runs with moving physical input were not used to establish mouse preservation. The Debug regression suite passed all 288 tests.

To repeat: generate the synthetic WAVs with scripts/prepare_pointing_audit.ps1, keep the actual taskbar and Obsidian visible, and run build/msvc-debug/buddy_tests.exe '[.natural-point-audit]'. The isolated test briefly focuses a native fixture and returns to the prior application. The app is not asked to click any target. Baseline probing with the previous product code used the same fixture without the after marker.
