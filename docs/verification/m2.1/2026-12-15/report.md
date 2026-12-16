# M2.1 drawing accuracy on local Gemma

15 December 2026 · Windows · Debug · muted floating panel at 520 × 400

The [five fixed questions](../../../../tests/fixtures/general-drawing.json) passed across the updated run and one focused retry. The baseline passed one of five. The first updated run passed four of five, with a broken label on the search diagram. The retry covered that case and a search in the opposite direction. The other four fixed questions were not rerun on the last binary.

The [results file](results.json) records the executable hashes, exact questions and expectations, every model plan including rejected attempts, measurements from the rendered SVG, screen captures and timings. All questions used synthetic content. Each question started in an empty chat. The test used the ordinary composer and Send button.

## What appeared

Times are seconds from submitting the question to the first animation frame with visible geometry. Calls include repairs within that request. The table uses the last observation of each question.

| Question | Baseline | Updated drawing | First frame | Calls |
| --- | --- | --- | ---: | ---: |
| Binary search | [Only 2 bracketed](before/search-1.png) | [8 marked and 10, 12, 14 retained](retry/search-1.png) | 23.71 | 1 |
| Water cycle | [Two arrows on top of one another](before/cycle-1.png) | [Evaporation → condensation → precipitation → evaporation](after/cycle-1.png) | 27.34 | 1 |
| Triangular prism | [About 6 × 6 canvas units](before/prism-1.png) | [Two triangles joined by three edges](after/prism-1.png), [rotated](after/prism-rotated.png) | 26.49 | 1 |
| Clock at three | [Face](before/clock-1.png) and [hands](before/clock-2.png) on separate steps | [Short hand right, long hand up, one center](after/clock-1.png) | 20.73 | 1 |
| Set intersection | [Passed after repair](before/sets-1.png) | [One X inside both A and B](after/sets-1.png) | 29.46 | 2 |
| Held-out left range | — | [Focus on build, intake through design bracketed](after/held-left-1.png) | 18.95 | 1 |
| Held-out inclusive end | — | [Focus on silver, gold through diamond bracketed](after/held-end-1.png) | 15.85 | 1 |
| Reversed search | — | [7 marked and 1, 3, 5 retained](retry/reverse-1.png) | 24.16 | 1 |

## Checks and failed attempts

- **Search.** The [first updated attempt](after/search-1.png) took 25.60 seconds. The cells were right but the label contained a template placeholder. The structured response now fixes both label strings. The model selects the side. In the retry, the focus arrow landed at x = 288. The right bracket covered x = 307–421 and the left bracket in the reverse check covered x = 155–269. Neither bracket included the midpoint.
- **Cycle.** The return path leaves the last box, runs outside all three boxes and ends at the first. The caption explains collection in bodies of water. The diagram has three stages with collection described in the caption.
- **Prism.** The first projection spanned 132.72 × 124.04 canvas units. The original and rotated projections each had six distinct vertices, nine edges and three edges at every vertex. Rotating changed the projection while connectivity stayed fixed. A separate native fixture checks 24 turns of 15 degrees at constant scale.
- **Clock.** Both hands start at (288, 176). The short hand ends at (360, 176) and the long one at (288, 68). The face and all twelve numerals stay visible with the hands.
- **Sets.** During the updated run the model first placed two circles of radius 80 at a distance of 176. Buddy rejected that plan. The repair reduced the distance to 100. The closest corner of the X bounding box was 15.67 units inside the nearer boundary. The caption described membership in both sets.
- **Clearing and cancellation.** After a drawing, “Text only: reply with the single word blue.” returned “blue” and cleared the lesson in all three runs. Stopping a new pulley drawing after dispatch left an empty canvas with one call and no repair. Stop to the idle UI was 95 ms in the updated run and 93 ms on the retry, sampled at 75 ms intervals with a further 450 ms observation. GPU shutdown and baseline Stop latency were not timed.

## Reproduction

1. Use the offline OpenAI-compatible llama-server build b12019-1052f7e1d on loopback. Load Gemma 4 12B IT QAT Q4_0 from snapshot `29d097773436b69ff9feafd636ab4cf873786537` as `google/gemma-4-12B-it-qat-q4_0-gguf:Q4_0`. This machine used Vulkan0 on an NVIDIA GeForce RTX 5070 Ti Laptop GPU. The server used one slot, 32,768 context tokens, all layers offloaded, flash attention, reasoning enabled with a 4,096 budget and no vision projector. Buddy requested 1,024 reasoning tokens and 2,048 completion tokens.
2. Use an isolated muted Debug profile. Follow the [live drawing procedure](../../../../TESTING.md#m21-live-local-drawing-gate). Use the questions in the order recorded for each run. Read the panel after each step and select Rotate right on the prism. Check the visible diagram against each expectation even if the caption is correct.
3. For timing, the loopback relay recorded the first nonempty content delta and server-reported tokens per second. Each attempt's first content time is relative to the original question. The panel used a scene mutation observer and the next animation frame. Recorded throughput ranged from 46.02 to 53.36 tokens/s. Build activity overlapped parts of the run, so these timings describe this workload only.

Both Debug and Release passed 324 standard test cases, including 96 focused drawing, lesson and controller cases. All three JavaScript tests and all nine offline geometry expectations passed. Physical microphone input, audible narration, other machines, cloud endpoints and repeatability on arbitrary questions remain untested here.
