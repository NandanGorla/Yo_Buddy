# Deferred work

Check [prerequisites](../RELEASE_ROADMAP.md#milestone-directory) and [working rules](../../../PROJECT.md#working-rules) before starting. The [product references](../PRODUCT_REFERENCES.md) explain the evidence IDs. Both items remain deferred until the owner requests them.

## M5b Direct IDE context plugin

Only if requested, expose a minimal read-only IDE selection, document and diagnostics bridge bound to the current project and explicit user gesture. Defer indefinitely unless owner requests direct IDE data. No broad IDE automation.

Confirm the requested IDE and version. Check built-in server support and the current plugin API before proposing Kotlin or installing a JDK or Gradle. Check whether one plugin can support Rider, CLion and PyCharm. The original fixture used Rider 2026.3 (263.7307.258). Use authenticated loopback and the [IDE checks](../../../TESTING.md#m5b--deferred-jetbrains-editor-context-plugin-checks). This bridge supplies editor context only. It cannot locate controls.

- **Failure cases** — Wrong project, stale selection, mismatched version and disconnected editor.
- **Acceptance** — A fixture shares solely the requested selection, revocation stops delivery and absence of the plugin never prevents teaching.
- **Implementation** — [Approved actions](06_ACTIONS.md#approved-actions) · Owner request · moderate complexity, medium reasoning

## M7.3 Managed chat runtime feasibility

Only upon separate request evaluate disk/RAM, startup, update, uninstall and license requirements of one optional local runtime against user-managed endpoints. No automatic model downloads or replacement of the configured local server.

- **Failure cases** — Insufficient disk/VRAM, incompatible model license, orphan worker and interrupted download.
- **Acceptance** — Report measured coexistence with Unreal, install size, full removal and a rollback to the existing endpoint. Require owner approval for packaging.
- **Implementation** — [Provider routing](05_INTELLIGENCE.md#provider-routing) · Owner request · moderate complexity, medium reasoning
