# YOLO26s · Allwinner A733

[Reference NBG](yolo26s_6_pcq_a733.nb) · [SHA-256](SHA256SUMS) · [Rebuild instructions](../docs/models.md)

This is the model used for the [A7Z video benchmark](../docs/benchmarks.md). It is tracked directly in Git. No Git LFS, model downloader or conversion container is needed to run it.

| Property | Value |
| --- | --- |
| File | `yolo26s_6_pcq_a733.nb` · 9,350,032 bytes |
| Target | A733 / VIP9000 · VIPLite 2.0 |
| Input | One RGB UINT8 image, 640×640 |
| Quantization | INT8 per-channel weights, 12 calibration iterations |
| Outputs | Three FP32 box tensors and three FP32 class tensors |
| Classes | 80 COCO categories |
| Source | [Ultralytics YOLO26s v8.4.0 weights](https://github.com/ultralytics/assets/releases/download/v8.4.0/yolo26s.pt) · [upstream code](https://github.com/ultralytics/ultralytics/tree/v8.4.0) |

From the repository root, run `sha256sum -c models/SHA256SUMS` on Linux or `shasum -a 256 -c models/SHA256SUMS` on macOS. The bundled launcher checks the NBG before execution. The [benchmark record](../docs/benchmarks.md) also identifies the original weights and intermediate ONNX by digest.

## Provenance and limitations

Converted on 2026-12-14 from pretrained Ultralytics weights. We exported a fixed-size ONNX, extracted six intermediate tensors, calibrated with the Model Zoo sample set and compiled to the A733 binary graph format with slice optimization. No additional training was performed. See [export](../tools/export.py) and [conversion](../tools/convert.sh). Model Zoo data, packages and the proprietary A733 compiler must be obtained separately.

The graph is hardware-specific. Repeatability of detections on a test clip does not establish mAP, robustness or suitability for a particular application.

## Model license

The upstream weights are from Ultralytics. The converted reference model is provided under the [GNU Affero General Public License v3.0](../LICENSE), with no warranty. See [Ultralytics licensing](https://www.ultralytics.com/license). The MIT license for the standalone runner does not apply to the NBG.
