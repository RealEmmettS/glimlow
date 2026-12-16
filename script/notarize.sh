#!/bin/bash
# Run with a private key file in the disposable signing directory. Never trace credentials.
set +x
set -euo pipefail
umask 077
artifact=$1
auth=(--key "$2" --key-id "$3" --issuer "$4")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
# The calling job enforces the overall time budget. Match Apple's usual submit command.
submit() {
  xcrun notarytool submit "$artifact" "${auth[@]}" --wait --output-format json "$@" >"$work/result.json"
}
if submit; then
  :
else
  status=$?
  # Retry a client crash once, only if the tool returned no submission or verdict.
  # The same signed bytes go through Apple's standard S3 path on retry.
  if [[ $status != 133 || -s "$work/result.json" ]]; then exit "$status"; fi
  echo 'Notary client stopped before returning a result. Retrying without S3 acceleration.' >&2
  submit --no-s3-acceleration
fi
if [[ $(plutil -extract status raw "$work/result.json") != Accepted ]]; then
  echo 'Apple did not accept the package. Review notarytool history before retrying.' >&2
  exit 1
fi
echo 'Apple accepted the signed installer.'
