#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")" && pwd -P)
usage() {
    echo 'Usage: ./run-stream.sh INPUT.mp4 NEW.csv rtsp://HOST:PORT/PATH [paced|max]'
    echo 'Build first with make stream. See docs/stream.md for device access.'
}
if [[ ${1:-} == --help ]]; then usage; exit 0; fi
if (( $# < 3 || $# > 4 )); then usage >&2; exit 2; fi
mode=${4:-paced}
if [[ $3 != rtsp://?* || ( $mode != paced && $mode != max ) ]]; then usage >&2; exit 2; fi
if [[ ! -r $1 || -e $2 ]]; then echo 'Use a readable MP4 and a new CSV path.' >&2; exit 1; fi
if (( EUID == 0 )); then echo 'Run this launcher as a regular user.' >&2; exit 1; fi
if [[ ! -x $root/build/a7z-encode || ! -x $root/build/a7z-publish ]]; then
    echo 'Run make stream first. See docs/stream.md.' >&2
    exit 1
fi
(cd "$root" && sha256sum --check models/SHA256SUMS.join)
if [[ -n ${ZOO:-} ]]; then
    VIP_LIB=${VIP_LIB:-$ZOO/common/npuruntime/lib_linux_aarch64/A733}
fi
if [[ -n ${VIP_LIB:-} ]]; then export LD_LIBRARY_PATH="$VIP_LIB${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"; fi
prefix=()
if [[ ${A7Z_SUDO_ENCODER:-0} == 1 ]]; then prefix=(sudo --); fi
"${prefix[@]}" "$root/build/a7z-encode" "$root/models/yolo26s_6_384_join_pcq_a733.nb" "$1" "$2" |
    "$root/build/a7z-publish" "$3" "$mode"
