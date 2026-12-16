# A7Z benchmarks

![Detection and HEVC throughput](assets/benchmark-en.svg)

## Detection with CSV output

We tested the three bundled INT8 graphs on the A733 NPU at 1008 MHz with the [published runners at b034516](https://github.com/xinlon-z/a7z-yolo26s/tree/b0345167e2db8aa67e2e70921dc1d6011167692e). Each run processed the same 600 frames of 1280×720 H.264 traffic footage at confidence 0.40. The timer covers file playback, CPU decode, preprocessing, NPU execution, postprocessing and CSV flush. It excludes model setup, overlays and encoding.

| Input and graph | Run 1 FPS | Run 2 FPS | Run 3 FPS | Median FPS | Median time (s) | Boxes per run |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 640×640 reference | 32.351 | 32.347 | 32.461 | **32.351** | 18.547 | 12,096 |
| 640×384 original | 58.482 | 58.466 | 58.440 | **58.466** | 10.262 | 11,581 |
| 640×384 optimized | 60.726 | 60.754 | 60.857 | **60.754** | 9.876 | 11,581 |

- **+3.9% at 640×384** with the same executable. The optimized graph changes concatenation. All six rectangular runs produced identical CSV rows at the logged precision. The [earlier +5.2% comparison](rect.md) also included host buffer changes.
- **+87.8% over 640×640** with the optimized graph. Both shapes preserve the full 640×360 image. Reducing the padding changes the detections. These counts cannot establish accuracy.
- [All nine runs](benchmark-runs.txt) include elapsed times and row hashes. See [clip and model hashes](#single-model-checks-and-digests) for exact comparisons.

### Reproduce the three-model comparison

After [board setup](../README.md#board-setup), keep `ZOO` or `VIP_LIB` exported if needed. Run from the repository root.

```bash
sha256sum -c models/SHA256SUMS*
./run.sh
./run-rect.sh
python3 tools/benchmark.py --suite traffic.mp4 --frames 600 --runs 3
```

The launchers build both executables and run smoke tests. The suite processes the entire file each time. Omit `--frames` for clips of unknown length. The suite checks frame counts across modes and row hashes within each mode, then reports whether the rectangular outputs match. A mismatch across graphs deserves inspection on your clip.

## Headless H.265 streaming

These earlier sender measurements include overlay, hardware encoding, RTSP/TCP and CSV. The long input repeats the 30 FPS clip ten times without re-encoding. Sending at 60 FPS plays it at twice its original speed.

| Test | Frames | FPS including first wait after negotiation | FPS between first and last sends |
| --- | ---: | ---: | ---: |
| Uncapped endurance | 6,000 | **60.648** | — |
| Uncapped packaged build | 600 | 60.715 | 61.002 |
| Paced packaged build | 6,000 | 59.952 | **60.000** |

The paced receiver decoded 6,000 of 6,000 frames without decoder errors. The sender waited 95.83 ms for the first frame. All 115,810 detection rows matched after frame renumbering. In the uncapped endurance test, six of 100 consecutive 60-frame windows fell below 60 FPS. These file tests measure throughput and pacing, without measuring camera latency or display refresh. Use the [receiver and sender instructions](stream.md#receive-and-publish) and [interval statistics](stream.md#measurements) to reproduce and interpret them.

## Historical 640×640 reference

Three consecutive runs of the same source build with CSV output enabled. The test file contained 600 frames. All three runs produced identical detection rows at the printed precision, including agreement with the earlier OpenCV reference implementation.

| Run | Frames | Boxes | Elapsed (ms) | FPS |
| --- | ---: | ---: | ---: | ---: |
| 1 | 600 | 12,096 | 18,651.807 | 32.168 |
| 2 | 600 | 12,096 | 18,663.185 | 32.149 |
| 3 | 600 | 12,096 | 18,639.029 | 32.191 |

**Median throughput was 32.168 FPS.** The file was decoded as fast as possible with `sync=false`. Timing starts immediately before playback and ends after the last result and CSV flush. It excludes model setup, display, encoding and camera capture. Do not infer individual frame latency from the reciprocal of throughput. The two slots overlap CPU work with NPU execution. Agreement with a prior run measures repeatability, not accuracy against labeled data.

## Baseline and improvement

The baseline is a single historical run of this project's original CPU decode, NPU inference and OpenCV postprocessing pipeline. Both versions processed all 600 frames with YOLO26s at 640×640 INT8 and a 0.40 confidence threshold. The baseline and optimized square detection rows match after normalizing their log formats.

| Metric | Original pipeline | Optimized square (median of three) | Change |
| --- | ---: | ---: | ---: |
| End-to-end throughput | 16.37 FPS | 32.17 FPS | +96.6% |
| Elapsed time | 36.662 s | 18.652 s | −49.1% |

With the frame count fixed, throughput gain is `(36662.293 / 18651.807 − 1) × 100` and elapsed time reduction is `(1 − 18651.807 / 36662.293) × 100`. Both calculations use the recorded milliseconds before rounding. These percentages describe file processing on this board, not isolated NPU speed.

## Historical square milestones

The milestone bars use the same 600-frame file. The original file pipeline took 36.662 s (16.37 FPS), the NEON and prefetch version took 20.583 s (29.15 FPS), and a pinned double-buffer run took 19.260 s (31.15 FPS). The final historical bar uses the three-run median above. These are historical end-to-end runs with multiple changes to the model build, host code, system load and logging. They do not isolate the effect of any one optimization. The model size is in decimal MB.

The [preview](assets/detections.png) uses [frame 202](assets/frame-202.csv) of a separate verification run with the bundled NBG. For legibility, the illustration shows 19 of the 27 rows at confidence ≥ 0.55. Colors indicate class, and percentages are rounded confidences. The timing runs use 0.40. Boxes can overlap and counts do not identify unique objects across frames.

## Square test conditions

- Radxa Cubie A7Z, Allwinner A733, Debian 13 arm64, kernel `6.6.98-8-aw2511`.
- VIPLite `2.0.3.2-AW-2024-08-30`, NPU at 1008 MHz, no competing NPU service.
- C++17 with `-O3`, GStreamer 1.26.2, CPU H.264 decoding, two videoconvert threads. No OpenCV runtime.
- YOLO26s, six outputs, INT8 PCQ, 640×640 RGB, confidence 0.4. The graph uses the slice optimization in [the conversion script](../tools/convert.sh).
- 20 seconds of 1280×720 H.264 traffic footage from [SHOX ART](https://www.pexels.com/video/busy-city-intersection-with-pedestrians-crossing-33865608/). Other edits and encodes can change detections.

## Single-model checks and digests

For your own 720p MP4, run the command below after [building](../README.md#board-setup). Supply the actual frame count of your clip or omit `--frames` to check consistency across runs. Each run writes a fresh temporary CSV. Frames without detections still count toward throughput.

```bash
python3 tools/benchmark.py models/yolo26s_6_pcq_a733.nb traffic.mp4 --runs 3 --frames 600
```

Only use `--digest` with the exact same video, model and preprocessing. The digest excludes the CSV header. Coordinates are printed to one decimal place and confidences to five.

| Artifact | SHA-256 |
| --- | --- |
| Source weights | `646f8bc3fe0a656803d95c294f7852321748cb29d13466a1af8862e2db384a1b` |
| Square six-output ONNX | `c444deb754b68e86c7b53b0c01522bd3ec3f678fc26b973ad8e6338e884b0e7f` |
| Square A733 NBG | `7c74dca89cd1c556894ddec2ed8c45b542e1d71a5eebe5a2308796a90a57ecda` |
| Test MP4 | `0880067fe1c79b31efba3fe9f22cb4bf75a6cdb27747d70ad8c76a5c54c729ca` |
| Square CSV rows | `9babdf27189271fe8b40fc617d5103a0730a2e1bc79de8711dea42ff1637ca6d` |
| Original rectangular NBG | `9e9f26d8f342f3f0692fdc53ab6815ba6782587ce577b26504089128bd160eb4` |
| Optimized rectangular NBG | `b84bb833e8229062aae287b89207b3f54b9dc2651c0852595da5c115eaa54de7` |
| Both rectangular CSVs, rows only | `dce9d1ba325bf954ce1a88f493d24a4affab70ac4aad43f7d255430765c37257` |

These identify the tested artifacts. Exporter versions, toolchain versions, calibration data, and graph metadata can affect the model digests.

## Host output buffers

To reduce CPU work on an A7Z with VIPLite 2.0.3.2-AW, run the same clip with host-allocated output buffers. The runtime must support importing logical addresses through `vip_create_buffer_from_handle`. Leave the variable unset to use the default VIPLite allocator.

```bash
./run.sh traffic.mp4 default.csv
A7Z_HOST_OUTPUTS=1 ./run.sh traffic.mp4 host.csv
cmp default.csv host.csv
```

The two slots still hold six FP32 outputs each. The runner allocates page-aligned memory, flushes it once at creation and invalidates it before reading each inference result. In separate instrumented runs, average postprocessing fell from 6.28 ms (three runs) to 2.25 ms (two runs). Output synchronization rose from 0.013 to 0.229 ms. Both operations overlap inference.

Four runs without instrumentation used the same 600-frame MP4 and the same executable. CPU seconds include user and system time across all process threads, measured over the entire process with Python's `resource.getrusage(resource.RUSAGE_CHILDREN)`. Each run produced the reference CSV digest above.

| Run | Output allocator | CPU seconds | FPS |
| --- | --- | ---: | ---: |
| 1 | VIPLite | 30.297 | 32.283 |
| 2 | Host | 28.452 | 32.233 |
| 3 | Host | 29.060 | 32.084 |
| 4 | VIPLite | 30.178 | 32.230 |

Host allocation saved 4.9% of total CPU time on average in this small sample. Throughput stayed near 32 FPS, so the option remains off by default.

## 40 FPS investigation at 640×640

The single-network pipeline has 25 ms per frame at 40 FPS. With the NPU at 1,008 MHz and memory at 1,800 MHz, the published graph took 29.99 ms per inference even on a repeated fixed input (driver mean over 100 iterations after five warmups). The following compiler experiments retained slice optimization, input dimensions and calibration.

| Additional compiler settings | Result |
| --- | --- |
| Enable split view and view tiling | Identical NBG SHA-256 |
| Enable split X and mixed split XZ | Identical NBG SHA-256 |
| Enable both NN small batch phases | Identical NBG SHA-256 |
| Enable NN tile access and average software tiling order | Identical NBG SHA-256 |
| Disable software tiling phases 1–3 | 35.57 ms fixed-input driver mean, 26.729 FPS on video |
| Enable concat optimization and set NT concat level to 2 | 30.00 ms fixed-input driver mean, 32.218 FPS on video |

Each distinct candidate ran once on the 600-frame clip and produced the reference detection digest. Neither improved throughput enough to replace the bundled model.

### Attention, upsampling and activation experiments

We kept the model input at 640×640 and used the same 600 frames, class list and 0.40 threshold. Driver time is the mean of 100 fixed-input inferences after five warmups. Each video measurement below is a single run. Small differences around 32 FPS may reflect run-to-run variation.

| Experiment | Driver (ms) | Video FPS | Boxes | Matched reference boxes |
| --- | ---: | ---: | ---: | ---: |
| Fold four attention permutations into MatMul transpose flags | 29.982 | 32.191 | 12,096 | 12,096 |
| FP16 Softmax intermediates | 29.872 | 32.338 | 12,142 | 11,218 |
| Disable the stream processor | 36.334 | 26.808 | 12,156 | 11,127 |

The attention rewrite preserved the CSV digest. The compiled layer table still contained two TensorTranspose operations. Enabling half-pixel coordinates for both nearest-neighbor upsampling layers produced a byte-identical NBG. The same happened when requesting TP upsampling, Softmax and Swish together.

For each frame and class we greedily matched boxes in descending IoU order, using each box once and requiring IoU ≥ 0.5. This measures agreement with the reference model. It cannot establish accuracy without ground truth.

**Failed detection experiment.** Replacing all 87 SiLU operations with ReLU in the generated graph while retaining the original weights and quantization removed all 87 standalone activation layers. The compiled layer count dropped from 239 to 138. Fixed-input inference took 22.413 ms. Video throughput reached 42.575 FPS with **zero detections**. Lowering the threshold to 0.05 still produced zero detections. Empty results also reduce CSV work. This experiment does not qualify as 40 FPS detection. A ReLU model would need training, recalibration and accuracy evaluation before a meaningful comparison.
