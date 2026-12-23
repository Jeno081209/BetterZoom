#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
source "$ROOT/ci/ndk-env.sh"
cd "$ROOT"
bash build.sh
mkdir -p release
version="$(python3 -c 'import json; print(json.load(open("manifest.json", encoding="utf-8"))["version"])')"
python3 scripts/package_levipack.py --root . --out "release/BetterZoom_v${version}.levipack"
