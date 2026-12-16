# Model routing and memory

Check [prerequisites](../RELEASE_ROADMAP.md#milestone-directory) and [working rules](../../../PROJECT.md#working-rules) before starting. The [product references](../PRODUCT_REFERENCES.md) explain the evidence IDs.

## M7.1 Capability-aware model routing

Provider interfaces and probes exist. Select user-assigned tiers by proven text/vision/schema/tool capabilities. Offer local-only, local-first, balanced and quality policies. Show why each model was selected. User manages chat servers. Managed runtimes require a later decision.

Use a pure `route(request, context) → {tier, model, reason}` function. Filter by privacy, user pins, endpoint availability and context length before considering difficulty. A single local model fills one slot. With none, offer only eligible cloud routes. Never infer offline execution from loopback alone. Compare the configured small and strong models using the [latency experiment](../CLICKY_COMPARISON.md#where-the-time-goes) and [router checks](../../../TESTING.md#m7--router-and-privacy).

- **Failure cases** — Misreported capabilities, endpoint forwarding, throttling and route change.
- **Acceptance** — A matrix of mock endpoints chooses the expected tier, unknown capabilities stay unknown, and local-only sends zero requests to remote origins.
- **Implementation** — [Provider routing](#provider-routing) · Evidence A2, F1 · moderate complexity, medium reasoning

## M7.2 Context, cost and escalation

Budget input, compact prior context, reject repetition, verify output, bound repair to one and ask before escalating. Explain routing, cost ceiling and optional reasoning settings. No silent paid calls or claims of exact token cost when provider usage is absent.

Check syntax, schema, truncation and repetition before offering a stronger model. Warn before reaching the spending cap and recheck attachment consent if the destination changes.

- **Failure cases** — Unknown price/tokeniser, partial stream, oversized context and retry storm.
- **Acceptance** — Fixture workloads meet the configured ceiling or stop before dispatch. Compare quality and token use on identical prompts, including failures and repairs.
- **Implementation** — [Provider routing](#provider-routing) · Evidence A1, A2 · high complexity, high reasoning

## M12.1 Private history and memory controls

Chat history currently lives in memory. Offer explicit persistence for chats, preferences, project notes and approved saved lesson references with inspection, edit, export, retention and deletion. No automatic raw capture, microphone, clipboard or key ingestion.

- **Failure cases** — Disk full, concurrent writes, interrupted migration and expired retention.
- **Acceptance** — Restart, edit and export a disposable profile. Delete an item and confirm it disappears from UI, storage-backed queries and future context. Document residual backup/storage limits.
- **Implementation** — [Stored context](#stored-context) · Evidence A1, B1 · moderate complexity, medium reasoning

## M12.2 Scoped search and retrieval

Add FTS5 retrieval scoped by project and purpose. Preview selected context and count its budget. Benchmark vectors separately only on demonstrated retrieval misses. No mandatory vector service or indiscriminate cross-project recall.

- **Failure cases** — Missing index, duplicate terms, hostile note text and empty results.
- **Acceptance** — A labelled 30-query set measures precision at five, latency and tokens. Deleted or excluded material appears zero times. Record keyword baseline before any optional semantic trial.
- **Implementation** — [Stored context](#stored-context) · Evidence A1, B1 · moderate complexity, medium reasoning

## Provider routing

**Proposed approach** — C++ provider adapters, WinHTTP and mock server.

Start in `src/providers/{provider.h,openai_compat.cpp,anthropic.cpp}`, `src/app/app_controller.cpp`.

- Consult the configured endpoint’s supported API and a mock trace. Record unknown capabilities separately from tested negative results.
- Bind credential to canonical origin and provider, redact keys, block silent remote fallback.
- Measure first token, tokens/s and cancelled-request lifetime.
- Unit-test capability and error decisions. Integrate the mock server with the real controller. Check for regressions in cancellation and stream decoding.

## Stored context

**Proposed approach** — C++ repository, versioned SQLite transactions and optional FTS5.

Start in `src/core/settings.cpp`, `src/app/app_controller.cpp`, `ui/js/{chat.js,main.js}`.

- Check SQLite build flags, journal handling, migration, private deletion semantics and FTS availability on the packaged build.
- Explicit retention, export and purge. Exclude raw screenshots, audio, secrets and clipboard from recall.
- Measure open and query p95, on-disk growth and idle worker cost.
- Unit-test policy with a temporary profile. Integrate migration, restart and removal. Check for regressions in interrupted writes and private sessions.
