#!/bin/bash
set -eu
cd "$(dirname "$0")"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"
tempfile="$(mktemp)"
trap 'rm -f "$tempfile"' EXIT
for f in tests/*.cpp; do
 g++ -std=c++11 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Itests/fake -IMobilKamera "$f" -o "$tempfile"
 if [ "$f" = tests/OtaTest.cpp ] && [ "$#" -eq 1 ]; then
   "$tempfile" "$1"
 else
   "$tempfile"
 fi
done
