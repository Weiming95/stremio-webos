#!/bin/bash
# tests/subpeek/run.sh: the subtitles checked before a stream plays (core/subpeek.c), against a fake file reader
cd "$(dirname "$0")/../.." || exit 1
T=$(mktemp -d); cc -std=c11 -g -fsanitize=address,undefined -Wall -Wextra -Isrc -Ithird_party/cjson tests/subpeek/test.c src/core/subpeek.c -o "$T/t" && "$T/t" 2>"$T/log"; r=$?; [ $r = 0 ] || grep -vF "[subpeek]" "$T/log"; rm -rf "$T"; exit $r
