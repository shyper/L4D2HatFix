#!/usr/bin/env bash
# Build L4D2HatFix.xex, a DashLaunch plugin (system DLL at 0x91C80000).
#
# Needs Python 3 and Zig 0.15.2. Zig is taken from $ZIG, else from the `ziglang` Python package
# (pip install ziglang==0.15.2), else from PATH.
set -euo pipefail

root=$(cd "$(dirname "$0")" && pwd)
out="${OUT:-$root/build}"
mkdir -p "$out"

if [[ -n "${ZIG:-}" ]]; then
    zig=("$ZIG")
elif python3 -c "import ziglang" 2>/dev/null; then
    zig=(python3 -m ziglang)
else
    zig=(zig)
fi
version=$("${zig[@]}" version)
[[ "$version" == 0.15.2 ]] || echo "warning: built and tested with Zig 0.15.2, found $version" >&2

target=(-target powerpc-freestanding-none -mcpu=ppc)
"${zig[@]}" cc "${target[@]}" -O2 -ffreestanding -fno-builtin -fno-stack-protector \
    -fno-unwind-tables -Wall -Wextra -Werror -c "$root/src/hatfix.c" -o "$out/hatfix.o"
"${zig[@]}" cc "${target[@]}" -c "$root/src/entry.S" -o "$out/entry.o"
"${zig[@]}" cc "${target[@]}" -nostdlib -static \
    "-Wl,-T,$root/src/plugin.ld,--entry=hatfix_entry_bridge" \
    "$out/hatfix.o" "$out/entry.o" -o "$out/hatfix.elf"
python3 -B -I -S "$root/tools/elf2xex/elf2xex.py" --dll 0x91C80000 "$out/hatfix.elf" "$out/L4D2HatFix.xex"
echo "Built $out/L4D2HatFix.xex"
