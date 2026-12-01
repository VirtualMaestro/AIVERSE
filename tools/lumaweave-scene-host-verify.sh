#!/usr/bin/env bash
# Required integration checks; skips/missing tests are not acceptance.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
platform="$(uname -s)"
case "$platform" in
  Darwin)
    if [[ $# -eq 0 ]]; then
      [[ -d /Volumes/KINGSTON/AIVERSE-builds ]] || {
        echo "Mount KINGSTON or supply an explicit build directory" >&2; exit 2;
      }
    fi
    build_default="/Volumes/KINGSTON/AIVERSE-builds/lumaweave-scene-host"
    ;;
  Linux) build_default="$HOME/AIVERSE-builds/lumaweave-scene-host" ;;
  *) echo "Use a macOS Metal or Linux EGL host" >&2; exit 2 ;;
esac
build="${1:-$build_default}"
jobs="${AIVERSE_JOBS:-4}"
mkdir -p "$build"
build="$(cd "$build" && pwd -P)"
run="$(mktemp -d "$build/evidence.XXXXXX")"
echo "Evidence: $run"
if [[ -n "$(git -C "$root" status --porcelain --untracked-files=no)" ]]; then
  echo "Tracked checkout is dirty; commit/stash changes before acceptance" >&2
  exit 2
fi
head="$(git -C "$root" rev-parse HEAD)"
printf '%s\n' "$head" | tee "$run/head.txt"
git -C "$root" status --short > "$run/git-status.txt"
uname -a > "$run/host.txt"
node --version >> "$run/host.txt"
npm --version >> "$run/host.txt"
cmake --version >> "$run/host.txt"
# Keep the repository-relative layout: ProjectPanel imports the canonical
# apps/editor/core/type-blocks.json outside the Studio web package.
# Stage tracked sources from the exact recorded commit, not local caches.
# The resolved package lock and all generated web assets stay in evidence.
webstage="$run/web-src"
webroot="$webstage/apps/studio-web"
mkdir -p "$webstage"
git -C "$root" archive "$head" apps/studio-web apps/editor/core |
  tar -xf - -C "$webstage"
# Fail early if staging ever breaks the cross-package schema import.
if [[ ! -s "$webroot/src/panels/generated/../../../../editor/core/type-blocks.json" ]]; then
  echo "Missing shared editor schema in staged Studio source" >&2
  exit 2
fi
(
  cd "$webroot"
  if [[ -f package-lock.json ]]; then
    npm ci --no-audit --no-fund
  else
    npm install --no-audit --no-fund
  fi
  npm run build
  npm run test:lighting
  npm run test:bridge
) 2>&1 | tee "$run/web.log"

targets=(aiverse_client
  aiverse_hybrid_ao_scene_policy_test
  aiverse_lumaweave_hybrid_ao_geometry_cooker_test
  aiverse_lumaweave_hybrid_ao_gpu_layout_test
  aiverse_lumaweave_hybrid_ao_alpha_registry_test
  aiverse_lumaweave_hybrid_ao_transmission_math_test
  aiverse_lumaweave_hybrid_ao_spatial_mips_test
  aiverse_gles_compute_source_test
  aiverse_lighting_lumaweave_exact_test)
tests=(hybrid_ao_scene_policy lumaweave_hybrid_ao_geometry_cooker
  lumaweave_hybrid_ao_gpu_layout lumaweave_hybrid_ao_alpha_registry
  lumaweave_hybrid_ao_transmission_math lumaweave_hybrid_ao_spatial_mips
  gles_compute_source lighting_lumaweave_exact skill_catalog skill_audit)
studio=OFF
if [[ "$platform" == Darwin ]]; then
  studio=ON
  targets+=(aiverse_studio aiverse_studio_render_lighting_tests
    aiverse_studio_metal_lighting_tests aiverse_client_controls_frame)
  tests+=(studio_render_lighting studio_metal_lighting client_controls_frame)
else
  targets+=(aiverse_lumaweave_gles_compute_test aiverse_lumaweave_gles_pbr_test)
  tests+=(lumaweave_gles_compute lumaweave_gles_pbr)
fi

cmake -S "$root" -B "$build/native" -DCMAKE_BUILD_TYPE=Release \
  -DAIVERSE_BUILD_TESTS=ON -DAIVERSE_BUILD_CLIENT=ON \
  -DAIVERSE_BUILD_STUDIO_HTML5="$studio" \
  -DAIVERSE_STUDIO_WEB_DIST="$webroot/dist" 2>&1 | tee "$run/configure.log"
cmake --build "$build/native" --config Release --target "${targets[@]}" \
  --parallel "$jobs" 2>&1 | tee "$run/build.log"
regex="$(IFS='|'; echo "${tests[*]}")"
printf '%s\n' "${tests[@]}" > "$run/expected-tests.txt"
ctest --test-dir "$build/native" -C Release --no-tests=error \
  --output-on-failure -V -R "^($regex)$" --output-junit "$run/ctest.xml" \
  2>&1 | tee "$run/ctest.log"
python3 - "$run" <<'PY'
import collections
import pathlib
import sys
import xml.etree.ElementTree as ET

run = pathlib.Path(sys.argv[1])
expected = set((run / "expected-tests.txt").read_text().splitlines())
cases = list(ET.parse(run / "ctest.xml").iter("testcase"))
counts = collections.Counter(c.get("name") for c in cases)
bad = [name for name in sorted(expected) if counts[name] != 1]
for c in cases:
    if (c.get("name") not in expected or
        c.get("status", "run") != "run" or
        any(c.find(tag) is not None for tag in ("failure", "error", "skipped"))):
        bad.append(c.get("name"))
if bad:
    raise SystemExit("Required tests missing, duplicated, skipped or failed: " + ", ".join(sorted(set(bad))))
print(f"Required CTest cases passed: {len(expected)}/{len(expected)}")
PY
if [[ "$platform" == Darwin ]]; then
  grep -Fq '[hybrid-ao-studio] admission, consumption, revocation and off PASS' "$run/ctest.log"
fi
echo "Scene-host integration checks PASS: $run"
