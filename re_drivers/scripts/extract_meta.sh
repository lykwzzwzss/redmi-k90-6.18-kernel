#!/bin/bash
# Extract ELF metadata, symbols, strings, disassembly for kernel modules
# usage: extract_meta.sh <ko> <meta_dir> <decompiled_dir>
set -e
KO="$1"; META="$2"; DEC="$3"
BN=$(basename "$KO" .ko)
mkdir -p "$META" "$DEC"
readelf -hSW "$KO" > "$META/$BN.header_sections.txt"
readelf -sW "$KO" > "$META/$BN.symbols.txt"
readelf -rW "$KO" > "$META/$BN.relocs.txt"
readelf -p .modinfo "$KO" > "$META/$BN.modinfo.txt" 2>&1 || true
nm -u "$KO" > "$META/$BN.undef.txt"
strings -a -t x -n 4 "$KO" > "$META/$BN.strings.txt"
# defined/external symbols with types and sizes
awk '$4=="FUNC" {printf "%08x %6d %s %s\n", strtonum("0x"$2), $3, $5, $8}' "$META/$BN.symbols.txt" | sort > "$META/$BN.functions.txt" 2>/dev/null || true
readelf -sW "$KO" | awk '$4=="FUNC" {print $2, $3, $5, $8}' > "$META/$BN.functions.txt"
readelf -sW "$KO" | awk '$7!="UND" && $4!="FUNC" && $4!="SECTION" && $4!="FILE" {print $2, $3, $4, $5, $7, $8}' > "$META/$BN.objects.txt"
# function list with sorted addresses
sort -k1,1 "$META/$BN.functions.txt" > "$META/$BN.functions.sorted.txt" || true
# disassembly with relocations (no raw insn to keep readable)
aarch64-linux-gnu-objdump -d -r --no-show-raw-insn "$KO" > "$DEC/$BN.disasm.txt"
# raw data dumps
aarch64-linux-gnu-objdump -s -j .rodata "$KO" > "$DEC/$BN.rodata.txt" 2>/dev/null || true
aarch64-linux-gnu-objdump -s -j .data "$KO" > "$DEC/$BN.data.txt" 2>/dev/null || true
echo "$BN: funcs=$(wc -l < "$META/$BN.functions.txt") undef=$(wc -l < "$META/$BN.undef.txt") strings=$(wc -l < "$META/$BN.strings.txt") disasm=$(wc -l < "$DEC/$BN.disasm.txt")"
