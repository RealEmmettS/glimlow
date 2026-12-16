# Publishing Glimlow

Glimlow's releases use the same Apple credential names as ND-300 and SD-300. The signing and notarization jobs run in Glimlow. GitHub [returns metadata for stored secrets](https://docs.github.com/en/rest/actions/secrets), so the original key exports or replacements are required. Do not copy private keys into this checkout or send them in chat.

## Public repository safeguards

- GitHub secret scanning and push protection are enabled. The **Glimlow release tags** ruleset limits creation, changes and deletion of `v*` tags to repository admins. A tag can release code only from the history of main. Only tag a reviewed commit. Review changes to every script and workflow that uses production credentials.
- The CI scope job runs a checksum-pinned Gitleaks scan with redacted output and rejects tracked signing files. Automatic publication also scans the staged release and site. Run `ci/check-secrets.sh` to scan Git history or `ci/check-secrets.sh dist public` to scan local output. The scanner runs on Linux x64 and Apple Silicon.
- The Apple job receives secrets only for its signing step. Pull requests, ordinary builds and website jobs cannot use these signing secrets. Its upload is restricted to the final named PKG. The public certificate, team name and trusted timestamp are intentionally present in signed software. Base64 is a transport encoding. The encrypted GitHub environment and temporary keychain protect the private keys.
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

With the Apple signing variables and export secrets supplied in your environment, run `script/package-macos.sh --sign-test` after building the Mac bundles. It writes `build-mac/Glimlow-signature-test.pkg`, checks the hardened runtime and trusted timestamps, and verifies both installed payloads. This command does not contact the notary service. The release job uses `--release` and additionally requires notarization and Gatekeeper acceptance.

The signing script verifies the [Apple Developer ID G2 intermediate](https://www.apple.com/certificateauthority/) against a pinned SHA-256 digest and Apple's trusted root. If a local Mac cannot build the certificate chain, install that public intermediate in the login Keychain with its default trust settings. Private identities imported by the script live only in a temporary keychain. The original search list is restored after signing.

## Connect the production website

The production environment permits main and `v*` tags. Its variables are `VERCEL_ORG_ID` and `VERCEL_PROJECT_ID` for the existing Glimlow project. Create an [access token](https://vercel.com/account/tokens) scoped to its Vercel team. Enter it only at the hidden prompt. This stores `VERCEL_TOKEN` in GitHub's production environment.

```sh
python3 script/release-setup.py --vercel
python3 script/release-setup.py
```

Direct main deployments from Vercel's Git integration are disabled in vercel.json. GitHub stages only public/ and vercel.json. The CLI stages production without assigning its domains, then [promotes that deployment](https://vercel.com/docs/cli/promote) after asset verification. The workflow checks the production HTML and catalog and requests a rollback if either differs.

## Make a release

- Set VERSION to the next unused, increasing stable version. All systems share major and minor numbers. For example, after 2.0.0 a Mac fix can ship as 2.0.1 with Windows and Linux still at 2.0.0. A Windows fix can then ship as 2.0.2. A shared 2.1.0 rebuilds every platform. Features must reach all three together.
- Land the tested code on main. Require **Glimlow CI** as the branch check when configuring branch protection. Use the newest main commit. Only push a matching tag when ready for the release to go public.
- A website-only change merged to main deploys after its checks without a tag. Mixed app and website changes ship together with the release.

```sh
git fetch origin --tags
git switch main
git pull --ff-only
test "$(git rev-parse HEAD)" = "$(git rev-parse origin/main)" || exit 1
version=$(cat VERSION)
git tag -a "v$version" -m "Glimlow $version"
git push origin "refs/tags/v$version"
```

The tag push authorizes publication. The workflow compares the tagged source with the previous public release. It signs the exact tested Mac bundles, submits the PKG to Apple, staples the accepted ticket, checks Gatekeeper and tests installation. Untouched platforms reuse verified assets at their existing versions. A draft release is checked against all expected digests before publication. The updater and browser use the same per-platform versions. The release is promoted automatically after the checks.

If a job fails, correct missing credentials or a transient service issue and rerun the workflow. If a release is already public, a rerun repairs website promotion using its existing catalog. Never move a published tag. Use a new patch for a code fix. Verify the public downloads separately with `python3 ci/release.py verify` after retrieving the current catalog with `python3 ci/release.py site` in a disposable checkout. Both commands use GitHub CLI. The site command updates public/releases.json in that checkout.
