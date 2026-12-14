# Build the six-output A733 model

The [tested NBG](../models/README.md) is already bundled. Follow these optional steps to rebuild it. A stock end-to-end ONNX or a model with a single output cannot be passed to this runner.

## 1. Export on a development machine

The tested exporter used Python 3.12 and Ultralytics 8.4.0. Obtain trusted [YOLO26s detection weights](https://github.com/ultralytics/assets/releases/download/v8.4.0/yolo26s.pt) and review [third-party terms](../THIRD_PARTY.md) first. Run from the repository root.

```bash
python3.12 -m venv .venv
. .venv/bin/activate
python -m pip install -r tools/requirements.txt
mkdir -p artifacts
python tools/export.py /path/to/yolo26s.pt artifacts/yolo26s_6.onnx
```

The script exports a static 640×640 graph with opset 16, removes downstream selection by extracting six reshape outputs and checks their shapes. Tensor names are specific to the pinned exporter. If extraction fails, check the version and inspect the graph before editing the output names.

## 2. Compile on x86-64 Linux

Follow the [Radxa A7Z download guide](https://docs.radxa.com/en/cubie/a7z/app-dev/npu-dev/model-zoo/model-zoo-download) to obtain the vendor image and Model Zoo. The [YOLO26 walkthrough](https://docs.radxa.com/en/cubie/a7s/app-dev/npu-dev/model-zoo/yolo26) also describes the A733 flow. We tested Model Zoo `v0.9.0-20260116-83a67d4b`, ACUITY 6.30.22 and VivanteIDE 5.11.0. The download page may list a newer release. The wrapper layout can change.

Set `ZOO` to the extracted directory containing `examples` and `scripts_model_convert`. Copy the repository and ONNX to this host if needed. Use a fresh output directory for each build.

```bash
export ZOO=/absolute/path/to/awnpu_model_zoo
docker run --rm --network none \
  -v "$ZOO:/zoo:ro" -v "$PWD/tools:/tools:ro" \
  -v "$PWD/artifacts:/work" --entrypoint /bin/bash \
  ubuntu-npu:v2.0.10.2 /tools/convert.sh /zoo /work/yolo26s_6.onnx /work/a733
```

The image must already be loaded. Inside an existing vendor container, run the same `bash /tools/convert.sh /zoo /work/yolo26s_6.onnx /work/a733` with appropriate mount paths. Set `ACUITY_PATH` and `VIV_SDK` if the compiler paths differ. The container may create root-owned output files.

The script copies vendor wrappers to the new output tree. It removes their optional directory changes in those copies to keep the relative calibration path valid. It uses the vendor `coco_12` sample list, 12 calibration iterations, INT8 per-channel weight quantization and `VSI_NN_ENABLE_SLICE_OPTIMIZE=1`. The calibration set is for reproducibility only. Evaluate on representative labeled data before deployment.

Copy `artifacts/a733/yolo26s_6_pcq_a733.nb` to the board. Retain the printed SHA-256 alongside the model. The board has no need for PyTorch, ACUITY or the conversion container.

## Runtime contract

| Buffer | Layout in memory |
| --- | --- |
| Input | One interleaved RGB UINT8 image, 640×640, unnormalized, padding value 114 |
| Outputs 0–2 | FP32 left, top, right and bottom distances from grid centers, channel first, 6400 / 1600 / 400 cells |
| Outputs 3–5 | FP32 logits for 80 COCO classes, channel first, same order |

The decoder uses strides 8, 16 and 32, selects the largest logit per cell, applies sigmoid, and restores clipped pixel coordinates. It applies no additional NMS. Shapes are checked at runtime. A matching shape alone does not establish compatible semantics.
