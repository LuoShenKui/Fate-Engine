#!/usr/bin/env bash
# Fresh-cloud bootstrap, Debian 13 x86-64. Does not modify system packages,
# machine-wide tools, GitHub, or an existing checkout/build. Requires network.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
usage() { echo 'Usage: bootstrap-debian-cloud.sh NEW_WORKSPACE FULL_COMMIT_SHA [--with-compat-shino]' >&2; }
if [[ $# -lt 2 || $# -gt 3 ]]; then usage; exit 2; fi
workspace="$1"; source_sha="$2"; fixture="${3:-}"
[[ "$source_sha" =~ ^[a-f0-9]{40}$ ]] || { echo 'Supply an exact commit SHA' >&2; exit 2; }
[[ -z "$fixture" || "$fixture" == '--with-compat-shino' ]] || { usage; exit 2; }
[[ "$(uname -s)" == Linux && "$(uname -m)" == x86_64 ]] || { echo 'Linux x86-64 required' >&2; exit 2; }
source /etc/os-release
[[ "$ID" == debian && "$VERSION_ID" == 13 ]] || { echo 'Debian 13 required for these pins' >&2; exit 2; }
for tool in git curl c++ gcc python3 dpkg-deb sha256sum; do command -v "$tool" >/dev/null || { echo "Missing $tool" >&2; exit 2; }; done
mkdir -p "$workspace"
workspace="$(cd "$workspace" && pwd)"
# Refuse to overwrite or reuse preexisting source/deps. The separate incremental
# continuation script is appropriate for existing builds.
if [[ -n "$(find "$workspace" -mindepth 1 -maxdepth 1 -print -quit)" ]]; then
  echo 'Workspace must be empty. Do not use this script to reset an active build.' >&2; exit 2
fi
cd "$workspace"
mkdir -p tools/apt/{lists/partial,cache/archives/partial,debs,sysroot} evidence scratch/runtime fixtures repo
chmod 700 scratch/runtime
export TMPDIR="$workspace/scratch" PIP_NO_CACHE_DIR=1

# Pin the source identity; no writable remote credential is needed.
git -C repo init --quiet
git -C repo remote add origin https://github.com/LuoShenKui/Fate-Engine.git
git -C repo fetch --depth=1 origin "$source_sha"
git -C repo switch --detach FETCH_HEAD
[[ "$(git -C repo rev-parse HEAD)" == "$source_sha" ]]

# User-space build tools. Rustup bootstrap archive hash was checked against the
# official 1.29.4 release checksum, then the compiler toolchain is pinned too.
python3 -m pip install --disable-pip-version-check --target tools/python cmake==4.5.1 ninja==1.13.2 > evidence/pip.log 2>&1
export CARGO_HOME="$workspace/tools/cargo" RUSTUP_HOME="$workspace/tools/rustup"
curl -fsSLo tools/rustup-init https://static.rust-lang.org/rustup/archive/1.29.4/x86_64-unknown-linux-gnu/rustup-init
printf 'dd881cd289f588cae10e098b675fe77e2dc66cba7246a2ef2381f33a0f363c13  tools/rustup-init\n' | sha256sum -c -
chmod 700 tools/rustup-init
./tools/rustup-init -y --no-modify-path --profile minimal --default-toolchain 1.94.1 > evidence/rustup.log 2>&1

# Exact Debian archive snapshot, package versions and byte hashes from the
# verified restart. No sudo, apt install or changes to /etc are used.
A="$workspace/tools/apt"
cp "$here/debian-packages.lock" "$here/debian-packages.sha256" "$A/"
cat > "$A/sources.list" <<'APT_SOURCES'
deb [signed-by=/usr/share/keyrings/debian-archive-keyring.gpg check-valid-until=no] https://snapshot.debian.org/archive/debian/20261221T000000Z/ trixie main
deb [signed-by=/usr/share/keyrings/debian-archive-keyring.gpg check-valid-until=no] https://snapshot.debian.org/archive/debian/20261221T000000Z/ trixie-updates main
deb [signed-by=/usr/share/keyrings/debian-archive-keyring.gpg check-valid-until=no] https://snapshot.debian.org/archive/debian-security/20261221T000000Z/ trixie-security main
APT_SOURCES
apt_args=(-o "Dir::Etc::sourcelist=$A/sources.list" -o 'Dir::Etc::sourceparts=-' -o "Dir::State::lists=$A/lists" -o "Dir::Cache=$A/cache" -o Debug::NoLocking=true -o APT::Get::List-Cleanup=false)
/usr/bin/apt-get "${apt_args[@]}" update > evidence/apt-update.log 2>&1
mapfile -t packages < "$A/debian-packages.lock"
(
  cd "$A/debs"
  /usr/bin/apt-get "${apt_args[@]}" download "${packages[@]}"
  sha256sum -c "$A/debian-packages.sha256"
  for p in *.deb; do dpkg-deb -x "$p" "$A/sysroot"; done
) > evidence/apt-download.log 2>&1

# Development package .so symlinks refer to the corresponding installed base
# runtime library. Only relink within our private sysroot, never /usr/lib.
L="$A/sysroot/usr/lib/x86_64-linux-gnu"
while IFS= read -r p; do
  target="$(readlink "$p")"
  if [[ -e "/usr/lib/x86_64-linux-gnu/$target" ]]; then
    ln -sf "/usr/lib/x86_64-linux-gnu/$target" "$p"
  else
    printf 'Base runtime soname not present: %s -> %s\n' "$p" "$target" >&2
  fi
done < <(find "$L" -maxdepth 1 -xtype l)
cp "$here/activate.sh" tools/activate.sh
source tools/activate.sh
export XDG_RUNTIME_DIR="$workspace/scratch/runtime"
unset DISPLAY

# Compatibility sample is opt-in and never a production art base.
fixture_args=()
if [[ "$fixture" == '--with-compat-shino' ]]; then
  curl -fsSL https://raw.githubusercontent.com/madjin/vrm-samples/e16eb187100149a315ad92c3c9968f1d5baa6c7d/vroid/beta/Sendagaya_Shino.vrm -o fixtures/shino-pinned-cc0.vrm
  printf '1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5  fixtures/shino-pinned-cc0.vrm\n' | sha256sum -c -
  fixture_args=(-DFATE_NATIVE_TEST_SHINO_VRM="$workspace/fixtures/shino-pinned-cc0.vrm")
fi
{ git -C repo show -s --format='%H %T %s'; c++ --version | head -1; cmake --version; ninja --version; rustc --version; cargo --version; } > evidence/bootstrap-identity.txt
# This preflight only verifies the software Vulkan device; never a Fate frame.
if ! "$FATE_SYSROOT/bin/vulkaninfo" --summary > evidence/vulkan-preflight.log 2>&1; then
  echo 'Software Vulkan preflight failed; inspect evidence/vulkan-preflight.log. CPU builds may still work.' >&2
fi
cmake -S repo/native -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INCLUDE_PATH="$FATE_SYSROOT/include;$FATE_SYSROOT_LIB/dbus-1.0/include" \
  -DCMAKE_LIBRARY_PATH="$FATE_SYSROOT_LIB" -DCMAKE_PREFIX_PATH="$FATE_SYSROOT" \
  -DFATE_NATIVE_TEST_VULKAN_OFFSCREEN=ON "${fixture_args[@]}" > evidence/configure.log 2>&1
ctest --test-dir build -N > evidence/ctest-list.log 2>&1
printf 'Configured %s in %s. No compile/runtime acceptance yet.\n' "$source_sha" "$workspace"
printf 'Start: source %q/tools/activate.sh; cmake --build %q/build --parallel 3\n' "$workspace" "$workspace"
