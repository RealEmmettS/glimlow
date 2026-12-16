# Glimlow engineering guide

Keep the native Windows, macOS and Linux applications in full feature parity. Use the shared C++20 engine for behavior, the preset registry for order and the HLSL source for all artwork. The native hosts own windows, screen saver setup, graphics presentation and power notifications. Preserve system locking, idle timing and existing saver choices during installation. Only change the selected saver through an explicit user action in Settings.

Update README.md, AGENTS.md and CLAUDE.md as part of the change that affects them. Keep AGENTS.md and CLAUDE.md identical. Update the browser demo, accessible controls, fallback recordings and tests for every new preset. Regenerate browser shaders with `python3 tools/shaders.py`. Test interrupted transitions and inspect motion on real hardware.

## Delivery rules

- All applications share major and minor versions. An isolated fix can advance just one platform's patch. The next shared release reunites every platform at one version. Add features to all platforms together.
- Changes run dependency-aware checks. Combine affected jobs for mixed changes. Uncertain scope requires full verification. A passing website-only change on main deploys automatically without a tag.
- Pushing a stable vMAJOR.MINOR.PATCH tag matching VERSION on main authorizes automatic publication and deployment once all required checks pass. Never push a release tag for routine validation.
- Preserve byte-identical, previously verified installers and their actual versions for untouched platforms. Keep Windows upgrade identifiers, ScreenFractal aliases, checksums and stable download names.
- Never expose signing keys to pull requests, write secrets to files in the repository, or publish an unsigned Mac release. Verify public downloads against the tested manifest.
