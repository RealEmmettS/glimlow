#!/bin/bash
set +x
set -euo pipefail
# Keep secrets out of the environment inherited by tools and subprocesses.
export -n APPLE_CERTIFICATE_P12_BASE64 APPLE_CERTIFICATE_PASSWORD \
  APPLE_INSTALLER_CERTIFICATE_P12_BASE64 APPLE_INSTALLER_CERTIFICATE_PASSWORD \
  APPLE_API_KEY_P8_BASE64 APPLE_API_KEY_ID APPLE_API_ISSUER_ID
cd "$(dirname "$0")/.."
version=$(cat VERSION)
out="$PWD/dist/Glimlow-macOS-universal.pkg"
case ${1:-} in
  --sign-test) out="$PWD/build-mac/Glimlow-signature-test.pkg";;
  --release|'') ;;
  *) echo "Usage: $0 [--sign-test | --release]" >&2; exit 2;;
esac
if [[ ${1:-} == --release || ${1:-} == --sign-test ]]; then
  : "${APPLE_CERTIFICATE_P12_BASE64:?Missing application export}" "${APPLE_CERTIFICATE_PASSWORD:?Missing application password}"
  : "${APPLE_INSTALLER_CERTIFICATE_P12_BASE64:?Missing installer export}" "${APPLE_INSTALLER_CERTIFICATE_PASSWORD:?Missing installer password}"
  if [[ $1 == --release ]]; then
    : "${APPLE_API_KEY_P8_BASE64:?Missing notarization key}" "${APPLE_API_KEY_ID:?Missing key ID}" "${APPLE_API_ISSUER_ID:?Missing issuer}"
  fi
fi
mkdir -p dist
work=$(mktemp -d)
work=$(cd "$work" && pwd -P)
cleanup() {
  if [[ -f "$work/signing.keychain-db" ]]; then
    if [[ -s "$work/original" ]]; then
      security list-keychains -d user -s "${original[@]}"
    fi
    security delete-keychain "$work/signing.keychain-db" >/dev/null
  fi
  rm -rf "$work"
}
trap cleanup EXIT
mkdir -p "$work/root/Applications" "$work/root/Library/Screen Savers"
app="$work/root/Applications/Glimlow.app"
saver="$work/root/Library/Screen Savers/Glimlow.saver"
ditto build-mac/Glimlow.app "$app"
ditto build-mac/Glimlow.saver "$saver"
sign=()
if [[ ${1:-} == --release || ${1:-} == --sign-test ]]; then
  umask 077
  chain="$work/signing.keychain-db"
  pass=$(openssl rand -hex 32)
  security list-keychains -d user | sed -E 's/^[[:space:]]*"//;s/"[[:space:]]*$//' >"$work/original"
  original=()
  while IFS= read -r item; do original+=("$item"); done <"$work/original"
  security create-keychain -p "$pass" "$chain"
  security set-keychain-settings -lut 3600 "$chain"
  security unlock-keychain -p "$pass" "$chain"
  # A fresh macOS keychain can lack the Developer ID G2 intermediate.
  curl -fsSL --retry 3 --max-time 60 https://www.apple.com/certificateauthority/DeveloperIDG2CA.cer -o "$work/G2.cer"
  echo "f16cd3c54c7f83cea4bf1a3e6a0819c8aaa8e4a1528fd144715f350643d2df3a  $work/G2.cer" | shasum -a 256 -c -
  security verify-cert -c "$work/G2.cer"
  # trustd can cache a missing intermediate across short-lived keychains. Put only
  # the verified public certificate in the hosted runner's login keychain.
  if [[ ${RUNNER_ENVIRONMENT:-} == github-hosted ]] &&
     ! security find-certificate -a -Z -c 'Developer ID Certification Authority' | grep -i 'f16cd3c54c7f83cea4bf1a3e6a0819c8aaa8e4a1528fd144715f350643d2df3a' >/dev/null; then
    security import "$work/G2.cer" -k "$HOME/Library/Keychains/login.keychain-db"
  fi
  security import "$work/G2.cer" -k "$chain"
  for kind in CERTIFICATE INSTALLER_CERTIFICATE; do
    blob="APPLE_${kind}_P12_BASE64"; pw="APPLE_${kind}_PASSWORD"
    printf %s "${!blob}" | base64 -D >"$work/cert.p12"
    security import "$work/cert.p12" -k "$chain" -P "${!pw}" -T /usr/bin/codesign -T /usr/bin/productsign -T /usr/bin/pkgbuild
  done
  security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$pass" "$chain" >/dev/null
  security list-keychains -d user -s "$chain" ${original[@]+"${original[@]}"}
  security find-certificate -c "Developer ID Application:" -p "$chain" >"$work/application.pem"
  security find-certificate -c "Developer ID Installer:" -p "$chain" >"$work/installer.pem"
  security verify-cert -p codeSign -c "$work/application.pem" -c "$work/G2.cer"
  security verify-cert -c "$work/installer.pem" -c "$work/G2.cer"
  # trustd may need a moment to see a keychain that has just joined the search list.
  trusted() {
    local identities
    identities=$(security find-identity -v "$chain") || return 1
    grep -F "$APPLE_SIGNING_IDENTITY" <<< "$identities" | grep -E 'Developer ID Application:.*"$' >/dev/null &&
      grep -F "$APPLE_INSTALLER_SIGNING_IDENTITY" <<< "$identities" | grep -E '"$' >/dev/null
  }
  for _ in {1..5}; do
    if trusted; then break; fi
    sleep 1
  done
  trusted || { security find-identity -v "$chain"; echo 'Both imported Developer ID identities must be trusted.' >&2; exit 1; }
  for product in "$app" "$saver"; do
    opts=()
    if [[ "$product" == "$app" ]]; then opts=(--entitlements macos/App.entitlements); fi
    codesign --force --timestamp --options runtime --keychain "$chain" --sign "$APPLE_SIGNING_IDENTITY" ${opts[@]+"${opts[@]}"} "$product"
    codesign --verify --strict "$product"
    info=$(codesign -dv --verbose=4 "$product" 2>&1)
    grep -Fx "TeamIdentifier=$APPLE_TEAM_ID" <<< "$info"
    grep -q '^Authority=Developer ID Application:' <<< "$info"
    grep -q '^Timestamp=' <<< "$info"
    grep -q 'flags=.*(runtime)' <<< "$info"
  done
  umask 022
  sign=(--sign "$APPLE_INSTALLER_SIGNING_IDENTITY" --keychain "$chain" --timestamp)
fi
pkgbuild --analyze --root "$work/root" "$work/components.plist"
python3 - "$work/components.plist" <<'PY'
import plistlib,sys
file=sys.argv[1]
with open(file,'rb') as f: items=plistlib.load(f)
for bundle in items:
    bundle.update(BundleIsRelocatable=False,BundleOverwriteAction='upgrade')
with open(file,'wb') as f: plistlib.dump(items,f)
PY
pkgbuild --root "$work/root" --component-plist "$work/components.plist" --install-location / \
  --identifier com.realemmetts.glimlow.pkg --version "$version" ${sign[@]+"${sign[@]}"} "$out"
if [[ -f "$work/signing.keychain-db" ]]; then
  security list-keychains -d user -s ${original[@]+"${original[@]}"}
  security delete-keychain "$chain"
  rm -f "$work/cert.p12"
fi
if [[ ${1:-} == --release ]]; then
  umask 077
  printf %s "$APPLE_API_KEY_P8_BASE64" | base64 -D >"$work/AuthKey.p8"
  xcrun notarytool submit "$out" --key "$work/AuthKey.p8" --key-id "$APPLE_API_KEY_ID" --issuer "$APPLE_API_ISSUER_ID" --wait --timeout 25m --output-format json >"$work/result.json"
  [[ $(plutil -extract status raw "$work/result.json") == Accepted ]] || { echo 'Apple did not accept the package. Check the submission in notarytool history.' >&2; exit 1; }
  xcrun stapler staple "$out"
  xcrun stapler validate "$out"
  spctl -a -t install -vv "$out"
fi
if [[ ${1:-} == --release || ${1:-} == --sign-test ]]; then
  pkgutil --check-signature "$out" | grep -F "Developer ID Installer:" | grep -F "($APPLE_TEAM_ID)"
fi
pkgutil --expand-full "$out" "$work/unpacked"
for binary in 'Applications/Glimlow.app' 'Library/Screen Savers/Glimlow.saver'; do
  path=$(find "$work/unpacked" -type d -path "*/$binary" -print -quit)
  codesign --verify --strict "$path"
  cmp "$work/root/$binary/Contents/MacOS/Glimlow" "$path/Contents/MacOS/Glimlow"
done
shasum -a 256 "$out"
