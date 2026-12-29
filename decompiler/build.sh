#!/usr/bin/env bash
# Builds yorune-decompile.exe. The engine is compiled once into build/; delete that folder to redo it.
set -e
cd "$(dirname "$0")"
mkdir -p build
core="xml marshal space float address pcoderaw translate opcodes globalcontext"
decompiler="capability architecture options graph cover block cast typeop database cpool comment stringmanage modelrules
 fspec action loadimage grammar varnode op type variable varmap jumptable emulate emulateutil flow userop expression
 multiprecision funcdata funcdata_block funcdata_op funcdata_varnode unionresolve pcodeinject heritage prefersplit
 rangeutil ruleaction subflow blockaction merge double transform constseq bitfield coreaction condexe override dynamic
 crc32 prettyprint printlanguage printc printjava memstate opbehavior paramid signature"
sleigh="sleigh pcodeparse pcodecompile sleighbase slghsymbol slghpatexpress slghpattern semantics context slaformat
 compression filemanage sleigh_arch inject_sleigh libdecomp"
flags="-O2 -std=c++17 -D_WINDOWS -w -Iengine -Izlib"
compile() {  # source object compiler flags...
    [ -f "$2" ] && [ "$2" -nt "$1" ] && return 0
    "${@:3}" -c "$1" -o "$2"
}
jobs=0
for name in $core $decompiler $sleigh; do
    compile engine/$name.cc build/$name.o g++ $flags &
    jobs=$((jobs + 1)); [ $jobs -ge 8 ] && { wait -n; jobs=$((jobs - 1)); }
done
for name in adler32 deflate inffast inflate inftrees trees zutil; do
    compile zlib/$name.c build/z_$name.o gcc -O2 -w -DNO_GZIP -Izlib &
done
wait
g++ -O2 -std=c++17 -D_WINDOWS -Iengine -Izlib -static src/*.cpp build/*.o -o yorune-decompile.exe
echo "built yorune-decompile.exe"
# what gives names to things in versions of the game whose code has changed (needs Rust; without it the patterns alone are used)
for porter in ../yorune-porter ../porter; do
    [ -f $porter/Cargo.toml ] && command -v cargo > /dev/null && (cd $porter && cargo build --release --quiet) && cp $porter/target/release/porter.exe yorune-names.exe && echo "built yorune-names.exe"
done; true
