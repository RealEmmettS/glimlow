#!/bin/bash
# Keep scanner output redacted. Never pass the scanner release credentials.
set -euo pipefail
case $(uname -sm) in
  'Linux x86_64') arch=linux_x64; checksum=551f6fc83ea457d62a0d98237cbad105af8d557003051f41f3e7ca7b3f2470eb;;
  'Darwin arm64') arch=darwin_arm64; checksum=b40ab0ae55c505963e365f271a8d3846efbc170aa17f2607f13df610a9aeb6a5;;
  *) echo "Run the scanner on Linux x64 or Apple Silicon." >&2; exit 1;;
esac
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
curl -fsSL --retry 3 --max-time 45 "https://github.com/gitleaks/gitleaks/releases/download/v8.30.1/gitleaks_8.30.1_${arch}.tar.gz" -o "$work/scanner.tgz"
echo "$checksum  $work/scanner.tgz" | shasum -a 256 -c -
tar -xzf "$work/scanner.tgz" -C "$work" gitleaks
if [[ $# -gt 0 ]]; then
  for path in "$@"; do
    "$work/gitleaks" dir --no-banner --redact=100 "$path"
  done
else
  "$work/gitleaks" git --no-banner --redact=100 --log-opts=--all .
  python3 - <<'PY'
import re, subprocess
files = subprocess.check_output(['git','ls-files','-z']).split(b'\0')
sensitive = re.compile(rb'(^|/)(\.env(\..+)?|\.vercel/.*|.*\.(p8(\.encrypted)?|p12|pfx|key|pem|cer|certSigningRequest|keychain(-db)?|mobileprovision))$',re.I)
if any(sensitive.search(f) and f.split(b'/')[-1] != b'.env.example' for f in files):
    raise SystemExit('A tracked filename looks like release credentials. Remove it from Git.')
PY
fi
