# Publishing Glimlow

Glimlow's releases use the same Apple credential names as ND-300 and SD-300. The signing and notarization jobs run in Glimlow. GitHub [returns metadata for stored secrets](https://docs.github.com/en/rest/actions/secrets), so the original key exports or replacements are required. Do not copy private keys into this checkout or send them in chat.

## Public repository safeguards

- GitHub secret scanning and push protection are enabled. The **Glimlow release tags** ruleset limits creation, changes and deletion of `v*` tags to repository admins. A tag can release code only from the history of main. Only tag a reviewed commit. Review changes to every script and workflow that uses production credentials.
- The CI scope job runs a checksum-pinned Gitleaks scan with redacted output and rejects tracked signing files. Automatic publication also scans the staged release and site. Run `ci/check-secrets.sh` to scan Git history or `ci/check-secrets.sh dist public` to scan local output. The scanner runs on Linux x64 and Apple Silicon.
- Keep the Apple job directly in `ci.yml`, with `environment: apple-signing`. It receives secrets only for its signing step. A called workflow can receive empty values for these secrets. Avoid broad secret inheritance. Pull requests, ordinary builds and website jobs cannot use these signing secrets. Its upload is restricted to the final named PKG. The public certificate, team name and trusted timestamp are intentionally present in signed software. Base64 is a transport encoding. The encrypted GitHub environment and temporary keychain protect the private keys.
- Keep credentials out of command traces, logs, issues and support attachments. If a secret is exposed, revoke it at the issuer, replace it in its GitHub environment, and review affected runs and releases. Rotate certificates before expiry. A new app identity requires updating the fingerprint as well as the protected export.

## Check what is configured

Use a trusted terminal on a Mac with Python 3.10+, OpenSSL, and the GitHub CLI authenticated to RealEmmettS/glimlow. Run from the repository root.

```sh
python3 script/release-setup.py
```

The command checks environment access rules, variables and secret names. Its exit status is nonzero until both environments are populated. It cannot validate the contents of existing GitHub secrets. The release workflow performs that verification.

## Prepare the Apple identities

1. On the Mac used to create the ES Development LLC certificates, open **Keychain Access → My Certificates**. Locate **Developer ID Application** and **Developer ID Installer**. Expand each and confirm a private key appears underneath.
2. [Export each identity](https://support.apple.com/guide/keychain-access/import-and-export-keychain-items-kyca35961/mac) separately with **File → Export Items**. Save password-protected files such as `Application.p12` and `Installer.p12` in a private folder outside Git. An exported public certificate alone cannot sign.
3. If the private keys are unavailable, have the Apple Developer team’s Account Holder create [new Developer ID certificates](https://developer.apple.com/help/account/certificates/create-developer-id-certificates/) for both roles. Create the signing requests on the Mac where you will install the certificates. Preserve the existing certificates used by other products.
4. Find the original App Store Connect team API key (`AuthKey_….p8`), key ID and issuer ID. If the key file is lost, use **App Store Connect → Users and Access → Integrations** to [create a replacement team API key](https://developer.apple.com/documentation/appstoreconnectapi/creating-api-keys-for-app-store-connect-api) with access to notarization. Keep the download in secure storage.
5. Substitute the paths below. The helper prompts privately for passwords and IDs. It checks the team, certificate type, expiry and matching private keys locally, then sends the seven values through standard input to GitHub CLI. A new application certificate updates the signing fingerprint.

```sh
python3 script/release-setup.py --apple ~/Keys/Application.p12 ~/Keys/Installer.p12 ~/Keys/AuthKey_EXAMPLE.p8
```

The [apple-signing environment](https://github.com/RealEmmettS/glimlow/settings/environments) permits only tags matching `v*`. Variables are `APPLE_SIGNING_IDENTITY` (SHA-1 fingerprint), `APPLE_INSTALLER_SIGNING_IDENTITY` (full Developer ID Installer name) and `APPLE_TEAM_ID`. If the legal identity changes, check those three values before provisioning.

### Verify signing without publishing

With the Apple signing variables and export secrets supplied in your environment, run `script/package-macos.sh --sign-test` after building the Mac bundles. It writes `build-mac/Glimlow-signature-test.pkg`, checks the hardened runtime and trusted timestamps, and verifies both installed payloads. This command does not contact the notary service. The release job uses `--release` and additionally requires notarization and Gatekeeper acceptance. The protected macOS 26 runner prints the Xcode and notary tool versions. It follows [Apple's notarization workflow](https://developer.apple.com/documentation/security/customizing-the-notarization-workflow) and the job has a 35-minute limit. If the client exits with SIGTRAP (133) and no result, it retries the same signed bytes once with S3 acceleration disabled. An Apple rejection, invalid response, failed signature or missing ticket stops delivery.

The signing script verifies the [Apple Developer ID G2 intermediate](https://www.apple.com/certificateauthority/) against a pinned SHA-256 digest and Apple's trusted root. If a local Mac cannot build the certificate chain, install that public intermediate in the login Keychain with its default trust settings. Private identities imported by the script live only in a temporary keychain. The original search list is restored after signing.

## Connect the production website

The Glimlow Vercel project uses its [GitHub integration](https://vercel.com/docs/git) with `RealEmmettS/glimlow`. GitHub Actions controls when a verified website reaches Vercel. No Vercel API credential, CLI login or active MCP session is needed by CI.

- In [Production settings](https://vercel.com/shaughv/glimlow/settings/environments/production), set Branch Tracking to `site-production` and keep automatic domain assignment enabled. The static output directory is `public`. Keep direct main deployments disabled in `vercel.json`.
- GitHub's `production` environment admits only `main` and `v*` tags. Run `python3 script/release-setup.py` to check these restrictions, the site branch and Apple signing configuration. Verify branch tracking separately in Vercel.
- `site-production` contains deployment snapshots. Never use it for feature work or merge it into main. Each push comes from the protected delivery job using the temporary GitHub Actions credential. A snapshot contains the tracked static files and `vercel.json`, the verified `releases.json` and `glimlow-deployment.json` recording the source commit, release tag and run. It contains no app sources, workflow files, installers or signing material.
- The workflow checks the [live marker](https://glimlow.vercel.app/glimlow-deployment.json), catalog and homepage. Allow time for propagation. After three minutes of mismatches it pushes the previous tree as a new commit and checks the restoration. A concurrent push blocks a stale rollback. Inspect [Vercel deployments](https://vercel.com/shaughv/glimlow/deployments) and the GitHub run if verification fails. Keep existing tags and published downloads intact.

## Select the release number

Every app release uses a single stable `vMAJOR.MINOR.PATCH` tag. All platforms share the first two numbers. The build, installer metadata and updater derive their version from the three numeric components in `VERSION`. Only change that file when preparing an app release. Leave it alone for documentation and website changes.

Start on the working branch with the functional changes committed. Run `git fetch origin --tags`, `gh release view --json tagName --jq .tagName` and `cat VERSION`. If the file still matches the latest public tag apart from its leading v, choose **one** command.

| Change | Command | Example from 2.4.9 |
| --- | --- | --- |
| Breaking change | `python3 ci/prepare.py --bump major` | 3.0.0 |
| Compatible feature, delivered on all platforms | `python3 ci/prepare.py --bump minor` | 2.5.0 |
| Compatible bug fix | `python3 ci/prepare.py --bump patch` | 2.4.10 |

If already prepared, skip the bump. Run `python3 ci/prepare.py` to preview the release. The planner checks ancestry, version order and local and remote tags. It uses the **committed** changes since the last public release. It never publishes. If the version changed, review `git diff -- VERSION`, run `git add VERSION` and `git commit -m "Prepare Glimlow $(cat VERSION)"`, then rerun the preview.

Major and minor releases select the entire matrix. Patch numbers advance globally even when only one platform changes. A Mac-only v2.0.1 followed by a Windows-only v2.0.2 leaves Mac at 2.0.1 and Linux at 2.0.0. A shared patch or v2.1.0 reunites all platforms. Every release includes the untouched files at their actual versions, verified against the previous catalog. Keep the checked-in v1.1.0 bootstrap catalog intact.

## Run the checks and deploy

1. Run `python3 ci/test_policy.py`, `python3 tools/shaders.py --check`, `ci/check-secrets.sh` and the applicable [platform checks](engineering.md). Check protected deployment settings with `python3 script/release-setup.py`. Correct missing credentials before delivery.
2. Push and review the branch. Require **Glimlow CI** as the branch check. Land the tested changes on main. Documentation alone runs policy and secret checks. A website-only push to main automatically deploys the site after checks using the latest published catalog. Skip tagging and go directly to verification. Mixed website and native changes ship together with the app release.
3. For an app release, confirm the exact main commit passed **Glimlow CI**. Set `reviewed_sha` to its full commit ID. Check the preview again on that commit. A full release requires linux, mac, web and windows and no carried-forward platforms. Stop if the plan differs from what was reviewed.

```sh
git switch main
git pull --ff-only origin main
git fetch origin --tags
python3 ci/prepare.py
```

Only an admin shipping an authorized release should run the next block. The tag push triggers automatic signing, publication and production deployment. Never use a release tag for a test run.

```sh
(
  set -eu
  test -z "$(git status --porcelain)"
  test "$(git branch --show-current)" = main
  test "$(git rev-parse HEAD)" = "$reviewed_sha"
  test "$reviewed_sha" = "$(git rev-parse origin/main)"
  python3 script/release-setup.py
  version=$(cat VERSION)
  git tag -a "v$version" -m "Glimlow $version"
  git push origin "refs/tags/v$version"
)
```

The tag run compares the source with the last public release. After **Glimlow CI** passes, a Mac rebuild signs the exact tested bundles, notarizes the PKG, staples the ticket, checks Gatekeeper and tests installation. The production job assembles the named files, generates `releases.json`, `updates.txt` and `SHA256SUMS.txt` and scans the output. It verifies GitHub draft digests, publishes the release, downloads and verifies the public files, then pushes the website snapshot to `site-production`. The same verification and recovery procedure applies to website-only deployments.

## Verify delivery and recover a failed run

Run from the deployed commit. Find the push for the exact tag or main for a website-only deployment. A commit can have both runs. Set `run_id` to the matching database ID.

```sh
gh run list --workflow ci.yml --event push --commit "$(git rev-parse HEAD)" --json databaseId,headBranch,status,conclusion,url
gh run watch "$run_id" --exit-status
```

For an app release run `gh release view "v$(cat VERSION)"` and `python3 ci/release.py verify-live --expect-tag "v$(cat VERSION)"`. For a website-only push run `python3 ci/release.py verify-live`. This checks the latest GitHub downloads, platform catalog and updater feed where available, plus production HTML, the catalog and the deployment marker. The tag option also requires the published source to match the checkout. The verifier uses a temporary directory and leaves the bootstrap file alone. Check the live selector and update offers on each platform.

If delivery fails, inspect `gh run view "$run_id" --log-failed` privately. Correct transient or credential issues and rerun the **whole workflow** with `gh run rerun "$run_id"` so scope is recomputed. If the tag is already the latest public release, the rerun repairs the site using the published catalog without replacing any downloads. Verify again after recovery. Never move, delete or reuse a release tag. Code changes require a fresh, higher version. If a failed tag consumed the planned number, choose the next unused valid number in `VERSION` and run the preview again. For an unpublished .0 tag, retain that tag and advance the patch on the same line. CI requires the matching .0 tag and its VERSION to be in the candidate history and rebuilds every platform.
