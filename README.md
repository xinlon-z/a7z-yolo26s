# YOLO26s on Radxa Cubie A7Z

[简体中文](README.zh-CN.md) · [Quick start](#quick-start) · [Model card](models/README.md) · [Benchmarks](docs/benchmarks.md)

On the same 600-frame 720p traffic clip, YOLO26s throughput on the A733 rose from **16.37 FPS to 32.17 FPS**, a **96.6% increase**.

The repository includes the tested 640×640 INT8 model and a three-frame test clip. No model export, Python runtime or OpenCV is required for detection.

![A busy crossing with pedestrians, cars, a bus, a bicycle, a traffic light and a handbag detected by YOLO26s](docs/assets/detections.png)

*Frame 202 · 19 boxes across six classes at confidence ≥ 0.55. The [full CSV for this frame](docs/assets/frame-202.csv) contains 27 boxes at the default 0.40 threshold. Footage by [SHOX ART](https://www.pexels.com/video/busy-city-intersection-with-pedestrians-crossing-33865608/).*

## Quick start

On an A7Z with [board dependencies](#board-setup) installed, run these commands from the repository root. Use an absolute path to the extracted Allwinner Model Zoo. Skip the export if the VIPLite headers and libraries are installed under `/usr/local`.

```bash
export ZOO=/absolute/path/to/awnpu_model_zoo
./run.sh
./run.sh traffic.mp4 detections.csv
```

The first command after setup checks the model digest, builds the C++17 runner and processes the bundled test pattern. Look for **NPU smoke test passed (3 frames)**. Zero detections on this synthetic input are normal.

For your own video, supply a **1280×720 H.264 MP4** and a new CSV path. To reproduce the preview threshold, use `./run.sh traffic.mp4 preview.csv 0.55`. The program writes detection rows, not a rendered video. The illustration above overlays those coordinates on the source frame.

## Performance

![A733 file throughput rose from 16.37 to 32.17 FPS (+96.6%). Both runs produced 12,096 detections in 600 frames.](docs/assets/performance-en.svg)

The baseline was our first CPU-decoded pipeline with OpenCV postprocessing and NPU inference. Processing all 600 frames took **36.66 s** in that run and **18.65 s** in the optimized build (median of three runs). That saved **49.1% of the time**. Both produced the same 12,096 detection rows at the logged precision.

The gain covers the full pipeline. Timing covers file playback, CPU decoding, NPU inference, postprocessing and CSV output. Model setup, live capture, display and re-encoding are excluded. See [measurements and checksums](docs/benchmarks.md).

| Stage | Implementation |
| --- | --- |
| Input | GStreamer decodes H.264 in process. A single pass halves the BGR image and writes RGB into the padded input. |
| Inference | VIPLite submits one network asynchronously. The CPU reads the previous result and prepares the next input in a second slot. |
| Output | ARM NEON scans class scores in channel order and restores original pixel coordinates. |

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
