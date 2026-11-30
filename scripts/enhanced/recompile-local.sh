#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
expected=aebdf3c14d1e4e4ed2c130d94bc1a0e97bd6d5bf39bdfdef33c3909c9cc4ba4c
input="${1:-game/files/default.xex}"
actual=$(sha256sum "$input" | cut -d' ' -f1)
[[ "$actual" == "$expected" ]] || { echo "Unsupported XEX checksum: $actual" >&2; exit 1; }
mkdir -p game/files
if [[ ! "$input" -ef game/files/default.xex ]]; then
  cp -- "$input" game/files/default.xex
fi
for path in game/files/default.xex ppc/example.cpp tools/example; do
  git check-ignore -q "$path" || { echo "Not ignored: $path" >&2; exit 1; }
done
bash scripts/setup_tools.sh
tools/XenonRecomp/build/XenonRecomp/XenonRecomp config/nfsmw.toml tools/XenonRecomp/XenonUtils/ppc_context.h
echo "Recompilation finished. Keep ppc/, tools/ and game/ local."
