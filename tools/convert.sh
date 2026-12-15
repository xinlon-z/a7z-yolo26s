#!/usr/bin/env bash
# Run inside the A733 compiler image. Never run the vendor scripts in the original tree.
set -euo pipefail
if [[ $# != 3 ]]; then
    echo "Usage: bash convert.sh MODEL_ZOO INPUT.onnx NEW_OUTPUT_DIR" >&2
    exit 2
fi
tools_dir=$(cd -- "$(dirname -- "$0")" && pwd -P)
zoo=$(realpath "$1")
graph=$(realpath "$2")
export ACUITY_PATH="${ACUITY_PATH:-/root/acuity-toolkit-whl-6.30.22/bin}"
export VIV_SDK="${VIV_SDK:-/root/Vivante_IDE/VivanteIDE5.11.0/cmdtools}"
export PATH="$ACUITY_PATH:$PATH"
export VSI_NN_ENABLE_SLICE_OPTIMIZE=1 VIV_VX_PRINT_UNOPTIMIZATION_HINT=1
test -s "$graph"
test -d "$VIV_SDK"
test -s "$zoo/examples/dataset/coco_12/dataset.txt"
mkdir -- "$3"
out=$(realpath "$3")
work="$out/examples/yolo26/convert_model"
mkdir -p "$work" "$out/examples/yolo26/model"
mkdir "$out/examples/dataset"
cp -R "$zoo/examples/dataset/coco_12" "$out/examples/dataset/"
cp "$zoo/examples/yolo26/convert_model/config_yml.py" "$work/"
cp "$zoo"/scripts_model_convert/pegasus_{import,quantize,export_ovx_nbg}.sh "$work/"
cd "$work"
name=yolo26s_6
cp "$graph" "$name.onnx"
# Use the flat layout required by config_yml.py's relative dataset path.
# Only edit disposable copies of the three v0.9.0 wrappers.
sed -i -E '/^[[:space:]]*pushd[[:space:]]+[$]NAME[[:space:]]*$/d; /^[[:space:]]*popd[[:space:]]*$/d' pegasus_*.sh
bash ./pegasus_import.sh "$name"
test -s "$name.data"
test -s "$name.json"
grep -q coco_12 "${name}_inputmeta.yml"
bash ./pegasus_quantize.sh "$name" pcq 12
test -s "${name}_pcq.quantize"
if [[ ${A7Z_FOLD_SPLIT:-0} == 1 ]]; then
    python3 "$tools_dir/fold_split.py" "$name.json"
fi
bash ./pegasus_export_ovx_nbg.sh "$name" pcq a733
nb="${name}_pcq_a733.nb"
test -s "../model/$nb"
cp "../model/$nb" "$out/$nb"
sha256sum "$out/$nb"
