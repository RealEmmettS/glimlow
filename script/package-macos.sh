#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(cat VERSION)
out="$PWD/dist/Glimlow-macOS-universal.pkg"
mkdir -p dist
work=$(mktemp -d)
cleanup() {
  if [[ -f "$work/signing.keychain-db" ]]; then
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
if [[ ${1:-} == --release ]]; then
  umask 077
  chain="$work/signing.keychain-db"
  pass=$(openssl rand -hex 32)
  security create-keychain -p "$pass" "$chain"
  security unlock-keychain -p "$pass" "$chain"
  for kind in CERTIFICATE INSTALLER_CERTIFICATE; do
    blob="APPLE_${kind}_P12_BASE64"; pw="APPLE_${kind}_PASSWORD"
    printf %s "${!blob}" | base64 -D >"$work/cert.p12"
    security import "$work/cert.p12" -k "$chain" -P "${!pw}" -T /usr/bin/codesign -T /usr/bin/productsign -T /usr/bin/pkgbuild
  done
  security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$pass" "$chain" >/dev/null
  for product in "$app" "$saver"; do
    opts=()
    if [[ "$product" == "$app" ]]; then opts=(--entitlements macos/App.entitlements); fi
    codesign --force --timestamp --options runtime --keychain "$chain" --sign "$APPLE_SIGNING_IDENTITY" ${opts[@]+"${opts[@]}"} "$product"
    codesign --verify --strict "$product"
    codesign -dv --verbose=4 "$product" 2>&1 | grep -Fx "TeamIdentifier=$APPLE_TEAM_ID"
  done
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
if [[ ${1:-} == --release ]]; then
  printf %s "$APPLE_API_KEY_P8_BASE64" | base64 -D >"$work/AuthKey.p8"
  xcrun notarytool submit "$out" --key "$work/AuthKey.p8" --key-id "$APPLE_API_KEY_ID" --issuer "$APPLE_API_ISSUER_ID" --wait --timeout 25m --output-format json >"$work/result.json"
  [[ $(plutil -extract status raw "$work/result.json") == Accepted ]] || { cat "$work/result.json"; exit 1; }
  xcrun stapler staple "$out"
  xcrun stapler validate "$out"
  pkgutil --check-signature "$out" | grep -F "($APPLE_TEAM_ID)"
  spctl -a -t install -vv "$out"
fi
pkgutil --expand-full "$out" "$work/unpacked"
for binary in 'Applications/Glimlow.app' 'Library/Screen Savers/Glimlow.saver'; do
  path=$(find "$work/unpacked" -type d -path "*/$binary" -print -quit)
  codesign --verify --strict "$path"
  cmp "$work/root/$binary/Contents/MacOS/Glimlow" "$path/Contents/MacOS/Glimlow"
done
shasum -a 256 "$out"
