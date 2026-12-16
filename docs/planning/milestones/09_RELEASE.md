# Windows releases

Check [prerequisites](../RELEASE_ROADMAP.md#milestone-directory) and [working rules](../../../PROJECT.md#working-rules) before starting. The [product references](../PRODUCT_REFERENCES.md) explain the evidence IDs.

## M10.1 Packaging and clean upgrades

Build on the existing packaging materials. Package a stable approved release slice with prerequisites, narrator files, corresponding sources, hashes and per-user upgrade/uninstall behaviour. Defer optional releases and signing purchases. Test only in a disposable VM.

Compare Inno Setup and WiX. Check WebView2 and VC++ prerequisites, optional removal of settings and themes, version stamping and log rotation. Include the license and notices.

- **Failure cases** — Missing WebView2/VC runtime, corrupt package, rollback and locked file.
- **Acceptance** — Clean install, offline use after setup, upgrade with existing settings, repair and uninstall each pass. Verify hashes, redistributable terms and actual shipped licenses.
- **Implementation** — [Release builds](#release-builds) · Owner request · high complexity, high reasoning

## M10.2 Release qualification

Gate each release scope on accessibility, supported OS/GPU, DPI, load, privacy, abuse resistance, dependency/secret audit, recovery and release notes. Record version and signing decision. No publishing, tagging or committing on the owner’s behalf.

Prepare the installer, SHA-256 checksums and release notes for GitHub Releases. Document SmartScreen behavior for unsigned builds and signing requirements. Follow the [release checklist](../../../TESTING.md#m10--packaging-and-release).

- **Failure cases** — Broken migration, missing notices, privacy regression, crash loop and unsigned installer UX.
- **Acceptance** — For the chosen slice produce a signed-off test ledger or blockers, checksums and known limitations. Repeat after upgrades and list unsupported platforms explicitly.
- **Implementation** — [Release builds](#release-builds) · Owner request · high complexity, high reasoning

## Release builds

**Proposed approach** — Current x64 CMake build and per-user Windows installer candidate.

Start in `CMakeLists.txt`, `CMakePresets.json`, `vcpkg.json`, `cmake/Kokoro.cmake`, `scripts/package_kokoro.ps1`, `THIRD_PARTY_NOTICES.md`.

- Compare packaged contents to pinned sources and actual dependency licenses. Check Windows runtime redistribution and signing terms.
- Check inputs, signing policy, licenses, secrets, private profiles and explicit uninstall choices.
- Record cold startup, package size and whole-tree measurements on each release candidate.
- Test upgrade fixtures. Install, repair and uninstall in a disposable clean Windows VM. Check for regressions in clean first run and user-data preservation.
