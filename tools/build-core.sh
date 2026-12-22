#!/usr/bin/env bash
# Porpoise - the title as a core file: porpoise_core.so, which Playtendoh loads into its own process and
# plays instead of starting eboot.bin (src/playtendoh_core.h).
#
#   bash tools/build-core.sh [OUT.so]     default: build/core/porpoise_core.so
#
# The same sources as the title (tools/build.sh), compiled again with PORPOISE_CORE and linked as the
# Dolphin core is (tooling/native/ps5-core.ld): an ELF64 shared object with its own copy of the C++
# library, whose imports are bound by name to the app that loads it. Left out, as the app has them: the
# Vulkan driver, the unwinder, emulated TLS, and the platform layer's heap and threads. The rest of that layer
# (libps5platform.a) comes along, as the app's payload SDK can be an older one: its C library and directory
# calls, and its executable and shared memory, which there gives Dolphin's recompilers 128 blocks at most and
# leaves the last game's memory in a new one.
#
# tools/build-porpoise.sh runs this once the title is built. On its own it needs build/core_imports.inc
# (tools/core-imports.py, from the Dolphin core) and makes the other generated files it lacks.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$root"
[[ $# -le 1 ]] || { echo "usage: ${0##*/} [OUT.so]" >&2; exit 2; }
out=${1:-$root/build/core/porpoise_core.so}
sdk="$root/.deps/native/ps5-payload-sdk"
[[ -x $sdk/bin/prospero-lld ]] || { echo "error: no SDK at $sdk; run make deps" >&2; exit 2; }
[[ -f build/core_imports.inc ]] || { echo "error: no build/core_imports.inc; build the Dolphin core first" >&2; exit 2; }
bash tools/make-title-inputs.sh
export PS5_PAYLOAD_SDK="$sdk" PS5_CLANG=${PS5_CLANG:-/usr/bin/clang-18}

objects="$root/build/core/obj"
mkdir -p "$objects" "$(dirname -- "$out")"
rm -f -- "$objects"/*.o

# One source: its object is the path with / as _. The flags are tools/build.sh's, and -fPIC.
compile() {
    local source=$1 object="$objects/${1//\//_}.o"
    shift
    sh "$root/tooling/prospero-clang18" -O2 -fPIC -ffunction-sections -fdata-sections -DPORPOISE_CORE "$@" \
        -c "$root/$source" -o "$object"
}
export root objects
export -f compile

debug=
[[ ${PLAYTENDOH_DEBUG:-OFF} != ON ]] || debug=-DPLAYTENDOH_DEBUG
title=(-Wall -Wextra -DPS5_RETROARCH_RADV -DPORPOISE $debug
    -I"$root/third_party" -I"$root/third_party/libretro" -I"$root/third_party/vulkan"
    -I"$root/third_party/libsmb2/include" -I"$root/third_party/libnfs/include" -I"$root/build")
smb2="$root/third_party/libsmb2"
nfs="$root/third_party/libnfs"
{
    # (the title's own start, crash report, sampler, heap and thread probe are the app's here)
    find src -type f \( -name '*.c' -o -name '*.cc' -o -name '*.cpp' \) | sort |
        while read -r source; do
            [[ $source == src/thread_probe.cpp ]] && continue
            if [[ $source == *.c ]]; then
                printf '%s\0' "$source -std=c11 ${title[*]}"
            else
                printf '%s\0' "$source -std=c++20 -fno-exceptions -fno-rtti ${title[*]}"
            fi
        done
    while read -r name; do
        printf '%s\0' "third_party/libsmb2/lib/$name -std=gnu11 -w -DHAVE_CONFIG_H -I$smb2/ps5 -I$smb2/include \
-I$smb2/include/smb2 -Dgetaddrinfo=porpoise_netfs_getaddrinfo -Dfreeaddrinfo=porpoise_netfs_freeaddrinfo \
-Dgetlogin_r=porpoise_netfs_getlogin_r -Dgethostname=porpoise_netfs_gethostname \
-D__isthreaded=porpoise_netfs_isthreaded -DSOL_TCP=IPPROTO_TCP"
    done < "$smb2/sources.txt"
    while read -r name; do
        printf '%s\0' "third_party/libnfs/$name -std=gnu11 -w -DHAVE_CONFIG_H -DNDEBUG -I$nfs/ps5 -I$nfs/include \
-I$nfs/include/nfsc -I$nfs/mount -I$nfs/nfs -I$nfs/nfs4 -I$nfs/portmap \
-Dgetaddrinfo=porpoise_netfs_getaddrinfo -Dfreeaddrinfo=porpoise_netfs_freeaddrinfo \
-Dgetprotobyname=porpoise_netfs_getprotobyname -Dgetservbyport=porpoise_netfs_getservbyport \
-Dgetnameinfo=porpoise_netfs_getnameinfo"
    done < "$nfs/sources.txt"
    printf '%s\0' "tooling/native/core_cxx_runtime.cpp -std=c++11 -fno-exceptions -fno-rtti"
} | xargs -0 -P "${JOBS:-$(nproc)}" -I{} bash -c 'set -euo pipefail; compile {}'

platform="$root/build/core/platform"
mkdir -p "$platform"
(cd "$platform" && ar x "$sdk/target/lib/libps5platform.a" \
    libc.o directory.o memory.o posix.o exec.o shm.o placement.o)

# Porpoise's own answers to these C library calls (tools/build-porpoise.sh), over the app's
wraps=()
for name in opendir readdir closedir fdopendir openat unlinkat fchmodat realpath getcwd mkdir open fopen; do
    wraps+=("--wrap=$name")
done
cat > "$root/build/core/exports.map" <<'MAP'
{ global: playtendoh_core_version; playtendoh_core_run; playtendoh_core_error; local: *; };
MAP
# (not the SDK's prospero-lld, which only links programs: it asks for -pie)
lld=$(command -v ld.lld-18 || command -v ld.lld)
"$lld" -m elf_x86_64_fbsd -shared -T "$root/tooling/native/ps5-core.ld" --build-id=sha1 \
    -z max-page-size=0x4000 -mllvm -emulated-tls --no-dependent-libraries --eh-frame-hdr --gc-sections -z undefs --version-script "$root/build/core/exports.map" --exclude-libs=ALL \
    "${wraps[@]}" --Map="$root/build/core/porpoise_core.map" -o "$out.full" "$objects"/*.o "$platform"/*.o \
    --start-group "$sdk/target/lib/libc++.a" "$sdk/target/lib/libc++abi.a" --end-group
objcopy=$(command -v llvm-objcopy-18 || command -v llvm-objcopy)
"$objcopy" --remove-section=.symtab --remove-section=.strtab "$out.full" "$out"
python3 - "$out" <<'PY'
# What Playtendoh's loader takes, checked here rather than on a console: FreeBSD's ABI, no PT_TLS, the
# three exports. Its imports are the app's to check (PlayTendoh: tools/core-imports.py check).
import struct, subprocess, sys
path = sys.argv[1]
data = open(path, 'rb').read()
assert data[:8] == b'\x7fELF\x02\x01\x01\x09', 'not ELF64 for the FreeBSD ABI'
headers, size, count = struct.unpack_from('<Q', data, 32)[0], *struct.unpack_from('<HH', data, 54)
kinds = [struct.unpack_from('<I', data, headers + i * size)[0] for i in range(count)]
assert 7 not in kinds, 'it has a PT_TLS segment: something was built without emulated TLS'
symbols = subprocess.run(['readelf', '--dyn-syms', '-W', path], check=True, capture_output=True, text=True).stdout
rows = [line.split() for line in symbols.splitlines()]
rows = [row for row in rows if len(row) >= 8 and row[0].endswith(':')]
exported = {row[7] for row in rows if row[6] != 'UND' and row[4] == 'GLOBAL'}
assert exported == {'playtendoh_core_version', 'playtendoh_core_run', 'playtendoh_core_error'}, exported
imports = sum(row[6] == 'UND' for row in rows)
print(f'==> [core] {path}: {len(data)} bytes, {imports} imports')
PY
