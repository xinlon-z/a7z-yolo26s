#!/usr/bin/env bash
# Keep input and output paths relative to the caller, including outside the repo.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")" && pwd -P)
if [[ ${1:-} == --help || $# -gt 3 ]]; then
    echo "Usage: ./run-rect.sh [VIDEO.mp4 [NEW.csv [THRESHOLD]]]"
    echo "No arguments: run the bundled three-frame NPU smoke test."
    if (( $# > 3 )); then exit 2; fi
    exit 0
fi
if [[ ! -r /dev/vipcore || ! -w /dev/vipcore ]]; then
    echo "VIPLite needs access to /dev/vipcore on an A733 board. See README.md." >&2
    exit 1
fi
if [[ ${A7Z_RECT_ORIGINAL:-0} == 1 ]]; then
    model="$root/models/yolo26s_6_384_pcq_a733.nb"
    manifest=models/SHA256SUMS.rect
else
    model="$root/models/yolo26s_6_384_join_pcq_a733.nb"
    manifest=models/SHA256SUMS.join
fi
(cd "$root" && sha256sum --check "$manifest")
if [[ -n ${ZOO:-} ]]; then
    export VIP_INCLUDE="${VIP_INCLUDE:-$ZOO/common/npuruntime/include}"
    export VIP_LIB="${VIP_LIB:-$ZOO/common/npuruntime/lib_linux_aarch64/A733}"
fi
if [[ -n ${VIP_LIB:-} ]]; then
    export LD_LIBRARY_PATH="$VIP_LIB${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
if [[ ! -r "${VIP_INCLUDE:-/usr/local/include}/vip_lite.h" ]]; then
    echo "Missing vip_lite.h. Set ZOO to the absolute Model Zoo path or set VIP_INCLUDE." >&2
    exit 1
fi
make -s -C "$root" build/a7z-yolo26s-rect
runner="$root/build/a7z-yolo26s-rect"
if (( $# )); then
    exec "$runner" "$model" "$@"
fi
if ! result=$("$runner" "$model" "$root/tests/smoke.mp4" 2>&1); then
    printf '%s\n' "$result" >&2
    exit 1
fi
printf '%s\n' "$result"
if ! grep -q '^frames=3 ' <<<"$result"; then
    echo 'Smoke test failed: expected three completed frames.' >&2
    exit 1
fi
echo 'NPU smoke test passed (3 frames).'
