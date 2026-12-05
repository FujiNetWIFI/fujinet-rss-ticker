#!/usr/bin/env bash
# build.sh -- a variant of the DOS programs, built from clean and kept apart
# with its maps, for emu/dos/run.sh (R2R=build/dos-NAME):
#
#   emu/dos/build.sh NAME [TICKER_DEFS] [make args...]
#   emu/dos/build.sh fake '-DTICKER_FAKE_DATA -DVISIT_SECS=5'
#   emu/dos/build.sh rig '' FEED_BASE=http://127.0.0.1:8099/
#
# (make doesn't rebuild on a flag change: the objects go first.) r2r/msdos
# is left with the variant; a plain `defoogi make msdos` puts the real one
# back.
set -euo pipefail
cd "$(dirname "$0")/../.."
NAME="${1:?usage: emu/dos/build.sh NAME [TICKER_DEFS] [make args...]}"
DEFS="${2:-}"
shift $(( $# >= 2 ? 2 : 1 ))
rm -rf build/ticker build/tickerjr build/tickvga r2r/msdos
defoogi make msdos TICKER_DEFS="$DEFS" "$@" > "build/dos-$NAME.log" 2>&1 || {
    tail -30 "build/dos-$NAME.log"; exit 1; }
rm -rf "build/dos-$NAME"
mkdir -p "build/dos-$NAME"
cp r2r/msdos/* build/*-msdos.map "build/dos-$NAME/"
grep -E 'Warning|Error' "build/dos-$NAME.log" || true
ls "build/dos-$NAME"
