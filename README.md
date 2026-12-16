# YOLO26s on Radxa Cubie A7Z

[简体中文](README.zh-CN.md) · [Quick start](#quick-start) · [HEVC streaming](docs/stream.md) · [Models](models/README.md) · [Benchmarks](docs/benchmarks.md)

Run YOLO26s on the Allwinner A733 NPU. The headless pipeline detects objects, draws labels, encodes 720p HEVC in hardware and publishes over RTSP/TCP. It sustained **60 FPS** on a 6,000-frame file test.

| Mode | INT8 input | Measured FPS | Entry point |
| --- | --- | ---: | --- |
| Reference detection + CSV | 640×640 | 32.35 | `./run.sh` |
| [Reduced padding + CSV](docs/rect.md) | 640×384 | 60.75 | `./run-rect.sh` |
| [Overlay + H.265 + RTSP + CSV](docs/stream.md) | 640×384 | 60.65 uncapped | `./run-stream.sh` |

Both shapes keep the full 640×360 image from a 1280×720 source. The rectangular model removes 128 rows of padding at each edge vertically. Detections differ between shapes. All three compiled models are included. Only streaming requires OpenCV and Cedar encoding libraries.

![A busy crossing with pedestrians, cars, a bus, a bicycle, a traffic light and a handbag detected by YOLO26s](docs/assets/detections.png)

*Frame 202 · 19 boxes across six classes at confidence ≥ 0.55. The [full CSV for this frame](docs/assets/frame-202.csv) contains 27 boxes at the default 0.40 threshold. Footage by [SHOX ART](https://www.pexels.com/video/busy-city-intersection-with-pedestrians-crossing-33865608/).*

## Quick start

On an A7Z with [board dependencies](#board-setup) installed, run these commands from the repository root. Use an absolute path to the extracted Allwinner Model Zoo. Skip the export if the VIPLite headers and libraries are installed under `/usr/local`.

```bash
export ZOO=/absolute/path/to/awnpu_model_zoo
./run.sh
./run.sh traffic.mp4 detections.csv
./run-rect.sh traffic.mp4 rect.csv
```

The first command after setup checks the model digest, builds the C++17 runner and processes the bundled test pattern. Look for **NPU smoke test passed (3 frames)**. Zero detections on this synthetic input are normal.

For your own video, supply a **1280×720 H.264 MP4** and a new CSV path. To reproduce the preview threshold, use `./run.sh traffic.mp4 preview.csv 0.55`. Both detection launchers write CSV rows. The illustration above overlays those coordinates on the source frame.

### Headless streaming

Follow the [build and receiver instructions](docs/stream.md) first. Supply an RTSP server that accepts publishing. The default mode sends at 60 Hz. Use `max` to measure throughput.

```bash
./run-stream.sh traffic.mp4 stream.csv rtsp://127.0.0.1:8554/traffic paced
```

The 60 Hz clock plays a 30 FPS file at twice its original speed. Camera capture and physical display refresh were outside the test.

## Benchmarks

![Three detection modes and headless streaming throughput](docs/assets/benchmark-en.svg)

Each graph processed the same 600-frame 720p clip three times. With the same executable, optimizing concatenation raised median throughput from **58.466 to 60.754 FPS (+3.9%)**. All six rectangular runs produced the same 11,581 detection rows. Throughput rose **87.8%** over the square model, with different detections.

Earlier 6,000-frame streaming tests averaged **60.648 FPS** uncapped, with six of 100 consecutive 60-frame windows below 60 FPS. The packaged sender averaged **60.000 FPS** between first and last paced writes, or **59.952 FPS** including the first wait. The receiver decoded all 6,000 frames.

[Reproduce the tests](docs/benchmarks.md) · [All nine detection runs](docs/benchmark-runs.txt) · [Streaming conditions](docs/stream.md#measurements)

<details>
<summary>Historical 640×640 baseline, optimizations and stage timings</summary>

![A733 file throughput rose from 16.37 to 32.17 FPS (+96.6%). Both runs produced 12,096 detections in 600 frames.](docs/assets/performance-en.svg)

The baseline was our first CPU-decoded pipeline with OpenCV postprocessing and NPU inference. Processing all 600 frames took **36.66 s** in that run and **18.65 s** in the optimized build (median of three runs). That saved **49.1% of the time**. Both produced the same 12,096 detection rows at the logged precision.

The 96.6% gain from 16.37 to 32.17 FPS covers the full pipeline. Timing covers file playback, CPU decoding, NPU inference, postprocessing and CSV output. Model setup, live capture, display and re-encoding are excluded. See [measurements and checksums](docs/benchmarks.md).

### Per-frame timings

These historical figures include a BGR copy. The current runner maps the sample directly.

We instrumented the optimized build on the A7Z and ran the same traffic clip three more times. The table pools all 1,800 frames, including the first frame of each run. P95 is the time within which 95% of frames completed that stage.

| Stage | Median (ms) | P95 (ms) | What we timed |
| --- | ---: | ---: | --- |
| Frame retrieval | 0.737 | 0.952 | Wait for a GStreamer sample and copy BGR pixels. H.264 decoding runs in the background |
| Preprocessing | 0.885 | 1.193 | Halve the image and convert BGR to RGB in one pass into the padded input, then flush the cache |
| Submission | 0.025 | 0.036 | Bind the input and six outputs and submit the VIPLite task asynchronously |
| **NPU inference** | **30.333** | **30.549** | Task execution time reported by the VIPLite driver |
| Main thread wait | 23.020 | 24.276 | Time inside `vip_wait_network` after the CPU finishes work on adjacent frames |
| Output synchronization | 0.012 | 0.020 | Invalidate caches for six output buffers and obtain their pointers |
| Postprocessing | 5.948 | 7.121 | Scan class scores with ARM NEON, compute confidence and restore source coordinates |
| CSV output | 0.120 | 0.244 | Buffer detection rows for this frame, excluding the final flush at file close |

**The rows overlap and cannot be added.** While the NPU processes the current frame, the CPU handles the previous result and prepares the next input. The main thread wait overlaps NPU inference.

The **32.17 FPS** measured above without instrumentation translates to one result every **31.09 ms** on average. In the profiling runs, latency from completion of the BGR copy to the end of postprocessing for that same frame was **60.68 ms** at the median and **62.86 ms** at P95. This includes time queued in the pipeline and excludes that frame’s retrieval and CSV output.

</details>

## Board setup

Use an A733 Linux image with read/write access to `/dev/vipcore`. Obtain VIPLite 2.0 headers and matching AArch64 libraries separately from the [Radxa Model Zoo guide](https://docs.radxa.com/en/cubie/a7z/app-dev/npu-dev/model-zoo/model-zoo-download). Install the build tools and GStreamer dependencies on Debian.

```bash
sudo apt-get update
sudo apt-get install build-essential pkg-config libgstreamer1.0-dev \
  libgstreamer-plugins-base1.0-dev gstreamer1.0-plugins-base \
  gstreamer1.0-plugins-good gstreamer1.0-libav gstreamer1.0-tools
```

The launcher uses `$ZOO/common/npuruntime/include` and `$ZOO/common/npuruntime/lib_linux_aarch64/A733`. Override with `VIP_INCLUDE` and `VIP_LIB` if needed. Use a fresh build directory when changing SDK versions.

<details>
<summary>Manual build, custom NBG and CSV format</summary>

```bash
export VIP_INCLUDE="$ZOO/common/npuruntime/include"
export VIP_LIB="$ZOO/common/npuruntime/lib_linux_aarch64/A733"
export LD_LIBRARY_PATH="$VIP_LIB${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
make -j2
./build/a7z-yolo26s models/yolo26s_6_pcq_a733.nb traffic.mp4 boxes.csv 0.4
```

Use a [compatible six-output NBG](docs/models.md) for a custom build. The optional CSV must be new. Omit the CSV and threshold for a throughput-only run. The default threshold is 0.4. Check the exit code before using a CSV. Failed runs may leave incomplete files.

```text
frame,class_id,confidence,x1,y1,x2,y2
```

Frame numbers start at 1. Class IDs use zero-based COCO order. Coordinates are original video pixels. A frame without detections has no rows but counts toward the summary on stderr.

</details>

<details>
<summary>Testing and troubleshooting</summary>

Run on any C++17 host with Make and Python 3. These tests need no NPU.

```bash
make test
python3 -m unittest discover -s tests
```

For repeated board tests, follow the [benchmark guide](docs/benchmarks.md). Check for NPU contention with `fuser /dev/vipcore`, check codec availability with `gst-inspect-1.0 avdec_h264` and check runtime paths with `ldd build/a7z-yolo26s`.

</details>

## License

The model-inclusive release is provided under [AGPL-3.0](LICENSE). The original runner and tooling are also available separately under [MIT](LICENSES/MIT.txt). See [third-party notices](THIRD_PARTY.md) and [contributing](CONTRIBUTING.md).
