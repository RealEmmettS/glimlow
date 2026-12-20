# Glimlow engineering guide

Keep the native Windows, macOS and Linux applications in full feature parity. Use the shared C++20 engine for behavior, the preset registry for order and the HLSL source for all artwork. The native hosts own windows, screen saver setup, graphics presentation and power notifications. Preserve system locking, idle timing and existing saver choices during installation. Only change the selected saver through an explicit user action in Settings.

Update README.md, AGENTS.md and CLAUDE.md as part of the change that affects them. Keep AGENTS.md and CLAUDE.md identical. Update the browser demo, accessible controls, fallback recordings and tests for every new preset. Regenerate browser shaders with `python3 tools/shaders.py`. Test interrupted transitions and inspect motion on real hardware.

## Artwork preferences

- Keep the Preferred style gallery, Color Preferences and Chaos slider in all native Settings windows. Use the same registry order, labeled keyboard controls and a visible selection. Regenerate the offline thumbnails from the artwork posters with `python3 tools/gallery.py --refresh` when the posters change.
- Load the account’s preferences before the first frame of every app, saver and preview start, including repeated Linux idle sessions and XScreenSaver. Save gallery clicks immediately and transition smoothly. F, 1–9 and 0 affect only this session. Changing the palette or motion must preserve a temporary style.
- Default to Automatic in Sequential order, all 15 styles included, Auto colors and Chaos 50. Keep the nonempty inclusion list shared with Shuffle. A saved favorite takes priority over both orders. Keep color variation and shading in the shared HLSL. Snap Chaos to multiples of 5 from 0 to 100. Preserve continuous clock rate on slider reversals across 50. Chaos changes artwork motion independently of style rotation, transitions, dimming and idle timing. Check rapid changes, multiple displays, restart, invalid data and the original reference frames.
- Keep Ember’s entire rotated view below the Burning Ship boundary at `k.y = 0`. Check all four corners at maximum zoom out and pan in portrait, landscape and ultrawide views. Refresh the poster, recording, thumbnail and visual reference together when changing the camera.

- Keep desktop system audio opt-in and session only. Never capture a microphone, record samples, open an audio stream for a saver or preview, or request audio access on launch. Test silence, permission denial, stop during startup and lock. Run the synthetic audio and motion checks before changing the response.
- Capture new media with `script/capture.sh build-mac/GlimlowLab` followed by the names of the changed presets. Review the recordings, compare all 15 visual references and check the WebGL demo and its fallback.

## Settings and updates

- Keep **Preview** in the Settings header. Horizontal trackpad gestures over the gallery turn one page at a time without selecting a style. Retain the page buttons and vertical scrolling. Preview the saved style or Automatic on all displays, using the included list during **Edit rotation**. Escape or a click returns to the same page and restores the interrupted session. Preview must never start audio capture, inhibit idle sleep or change saver settings.
- Keep C available in the desktop app. Provide a visible update check and explicit consent before installation. **Activate Glimlow** selects the installed saver on Mac and Windows. **Restore Previous Saver** returns to the saved choice. Preserve the backup on repeated activation and verify changes before reporting success. **Configure Timer** must open the actual saver timer, under Wallpaper → Screen Saver on macOS 26+ and Lock Screen on macOS 13–15. Offer a manual choice if automatic selection fails. Linux uses **Activate Glimlow**, **Save Timer** and **Disable Autostart** for its session monitor. Do not change lock or password policy.
- Keep the updater and website on the same per-platform catalog. Compare numeric versions, validate each download against its named SHA-256 digest, preserve installer type and architecture, and reject downgrades. On Windows explain the MSI upgrade to portable users.
- Report real installer bytes on all three desktops. Use the final response length for determinate progress, fall back to the received amount when the length is unknown, and keep cancellation separate from installation. Test partial transfers, redirects, cancellation and failure. Preserve access to audio Off while downloading.
- Keep the app, installer, favicon, touch icon and site mark in sync. Run `swift tools/icons.swift` from the repository root when replacing `docs/icon-source.png`. Verify the small sizes and both Mac architectures.
- Exercise the native catalog test on each OS and verify releases with the procedures in [the engineering guide](docs/engineering.md) and [the signing guide](docs/releasing.md).
- Use the macOS Settings window as the reference for all three native hosts. Keep the icon, version and update check together. Use three rows with right-aligned actions for playback, the timer and the previous choice or autostart. Show real state and retain each desktop’s native controls. Compare the Windows and Linux settings preview artifacts with Mac Settings after UI changes. Keep the GTK download controls in the header and test scrolling to the last saver row on short displays. Keep test previews out of release assets.
- Keep Mac Settings in one compact, nonmodal window with separate rows for the saver, timer and previous choice. Opening Settings must never prompt for Automation permission. Show **Selected** only when macOS confirms Glimlow. With no saved choice, offer **Choose Saver**. Test the window in light and dark appearances with a long saver name.

## Choose the delivery path

- Documentation alone runs policy and secret checks. Website-only changes, including accompanying docs, deploy automatically after checks pass on `main`. Leave `VERSION` alone and do not tag either case. Verify website deployments with the procedure below.
- On the first push of a topic branch, CI checks all changes since the branch split from main. A missing or ambiguous base, an empty diff or a forced push triggers full validation. Push the topic branch before landing it on main.
- CI combines the affected platforms for mixed changes. A single host fix runs that host's jobs. Shared artwork, unknown scope, scheduled runs and manual validation run the full matrix. Mixed app and website changes wait for a release tag. Use **Glimlow CI** as the required aggregate check.
- A push of a new stable `vMAJOR.MINOR.PATCH` tag matching `VERSION` on main authorizes automatic publication and deployment after all required checks pass. Only repository admins can push release tags. Never push a release tag for routine validation.

## Prepare the app version

Use one increasing sequence of tags across all platforms. `VERSION` is the build source and contains three numbers without the leading v. On the working branch, commit the functional changes first, then run `git fetch origin --tags`. Compare `cat VERSION` with `gh release view --json tagName --jq .tagName`. If they match apart from the v, bump once using **one** command below. If already advanced, review the pending number and skip the bump.

| Change since the last public tag | Command | Example from 2.4.9 |
| --- | --- | --- |
| Major (main) version for incompatible changes, reset minor and patch | `python3 ci/prepare.py --bump major` | 3.0.0 |
| Minor version for compatible new features on all platforms, reset patch | `python3 ci/prepare.py --bump minor` | 2.5.0 |
| Patch for compatible bug fixes, preserve major and minor | `python3 ci/prepare.py --bump patch` | 2.4.10 |

- CI runs all platforms when the scope planner, its policy tests or the release publisher change. Those changes alone require no app version bump. The publisher starts release notes at the last public release, skipping failed tags.
- Run `python3 ci/prepare.py` to preview the committed diff from the latest public release. Check the required jobs and installers to carry forward. It never tags or publishes. If you bumped, review `git diff -- VERSION`, then run `git add VERSION` and `git commit -m "Prepare Glimlow $(cat VERSION)"`. Never hand-edit generated version resources or the bootstrap catalog.
- All applications share major and minor versions. Ship features together. An isolated patch rebuilds affected platforms and preserves the verified bytes, checksums and actual versions of untouched installers. For example, after v2.0.0, a Mac-only v2.0.1 and Windows-only v2.0.2 leave Linux at 2.0.0 and Mac at 2.0.1. A shared fix or v2.1.0 reunites all three. Preserve Windows upgrade identifiers, ScreenFractal aliases and stable download names.
- Run the relevant tests in [engineering](docs/engineering.md), `python3 ci/test_policy.py`, `python3 tools/shaders.py --check` and `ci/check-secrets.sh`. Review the changes, push the branch and land the tested code on main. Confirm the exact main commit passed **Glimlow CI**. Check both protected environments with `python3 script/release-setup.py` before tagging. Resolve any omissions using [the signing guide](docs/releasing.md).

## Publish a release

From the repository root, set `reviewed_sha` to the full commit ID from the successful main run. Use this block only for an authorized release. Stop if main advanced beyond the reviewed commit or the plan differs from the intended release. For a full release expect linux, mac, web and windows, with nothing carried forward.

```sh
(
  set -eu
  test -z "$(git status --porcelain)"
  git switch main
  git pull --ff-only origin main
  git fetch origin --tags
  test "$(git rev-parse HEAD)" = "$reviewed_sha"
  test "$reviewed_sha" = "$(git rev-parse origin/main)"
  python3 ci/prepare.py
  python3 script/release-setup.py
  version=$(cat VERSION)
  git tag -a "v$version" -m "Glimlow $version"
  git push origin "refs/tags/v$version"
)
```

After the tag checks pass, the `sign` job in `.github/workflows/ci.yml` accesses its own protected environment. Keep it directly in the calling workflow so it receives environment secrets without broad inheritance. Only after successful signing or an expected skip can `delivery.yml` run. The macOS 26 signing job submits the same signed installer once more without S3 acceleration only if the notary client crashes with exit 133 and produces no result. A rejection always stops publication. For a rebuilt Mac target, the tag-only `apple-signing` environment signs the tested app, saver and PKG, notarizes and staples the installer, then checks Gatekeeper and installation. The `production` job assembles the release, checks SHA-256 digests, verifies the GitHub draft, publishes it and checks the public downloads. A website-only deployment reuses the published catalog and skips signing and app publication.

After verification, GitHub Actions pushes only the tracked `public/` files and `vercel.json` with the verified catalog and a deployment marker to `site-production`. Vercel tracks that branch for automatic production deployment. Leave direct main deployment disabled. Never merge or push development work into `site-production`. No Vercel access token or interactive MCP session is required during CI. The workflow checks the live marker, catalog and homepage. If they fail to match, it pushes the previous website tree as a new commit, checks the restoration and reports failure.

## Verify or recover

1. Run `gh run list --workflow ci.yml --event push --commit "$(git rev-parse HEAD)" --json databaseId,headBranch,status,conclusion,url`. Select the run for the exact tag or, for a website-only deploy, main. Set `run_id` to its database ID and run `gh run watch "$run_id" --exit-status`. Check delivery as well as **Glimlow CI**.
2. From the deployed commit run `gh release view "v$(cat VERSION)"` and `python3 ci/release.py verify-live --expect-tag "v$(cat VERSION)"` for a release. For a website-only push use `python3 ci/release.py verify-live`. Check the download selector, per-platform versions and updater against the published assets.
3. Inspect failures with `gh run view "$run_id" --log-failed` privately. After resolving a transient or credential failure use `gh run rerun "$run_id"` for the **whole** workflow so it recomputes scope. An already public latest tag recovers the site using its existing assets. For a code fix choose a fresh unused version. If the first tag on a release line failed before publication, advance the patch in `VERSION` manually and rerun the preview. The matching .0 tag must be an ancestor and the new tag rebuilds all platforms. Never force, move, delete or reuse a release tag.

Keep Apple signing and website delivery in separate protected environments. Only the delivery steps that need repository access receive the short-lived GitHub credential. Never expose signing or production access to pull requests, forks or ordinary builds. Restrict uploads to explicitly named artifacts. Keep private keys, credentials, local environment files and keychains outside Git, artifacts, logs and public/. Fail closed on any secret finding, rejected notarization, missing ticket or changed checksum. Never publish an unsigned Mac release.
