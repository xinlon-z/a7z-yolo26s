# a7z-yolo26s

[简体中文](README.zh-CN.md) · [Model conversion](docs/models.md) · [Benchmarks](docs/benchmarks.md)

Run **YOLO26s at 640×640** on the Allwinner A733 NPU in a Radxa Cubie A7Z. A C++17 command-line tool reads a 1280×720 H.264 MP4, runs detection on every decoded frame and optionally writes bounding boxes to CSV.

**32.17 FPS** median across three 600-frame runs on one board. This measures offline decoding through detection and CSV output. Input capture, rendering, re-encoding and model initialization are outside the measurement. [Test conditions and checksums](docs/benchmarks.md)

## How it works

| During inference on frame *k* | Work |
| --- | --- |
| NPU | Run YOLO26s in the current slot |
| CPU | Decode boxes from frame *k − 1*, then prepare frame *k + 1* in the other slot |

- The CPU decoder feeds an in-process GStreamer appsink. There is no raw video pipe.
- A single pass halves the image and converts BGR to RGB in the padded NPU input buffer.
- One network runs asynchronously. While the NPU owns one slot, the CPU reads the previous result and refills the other slot.
- ARM NEON scans class scores in their native channel order. The scalar path is covered by the same tests.

## Build on the board

Use an A733 Linux image with working `/dev/vipcore` access and a compatible VIPLite 2.0 runtime. Obtain the A733 SDK separately using the [Radxa Model Zoo guide](https://docs.radxa.com/en/cubie/a7z/app-dev/npu-dev/model-zoo/model-zoo-download). The following example uses Debian and a user-supplied Model Zoo directory.

```bash
sudo apt-get update
sudo apt-get install build-essential pkg-config python3 libgstreamer1.0-dev \
  libgstreamer-plugins-base1.0-dev gstreamer1.0-plugins-base \
  gstreamer1.0-plugins-good gstreamer1.0-libav gstreamer1.0-tools

export ZOO=/absolute/path/to/awnpu_model_zoo
export VIP_INCLUDE="$ZOO/common/npuruntime/include"
export VIP_LIB="$ZOO/common/npuruntime/lib_linux_aarch64/A733"
export LD_LIBRARY_PATH="$VIP_LIB${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
make -j2
./build/a7z-yolo26s --help
```

If the correct shared libraries are already installed in `/usr/local/lib`, set only `VIP_INCLUDE`. Rebuild in a fresh checkout when changing SDK versions.

## Detect

Supply a [six-output INT8 PCQ NBG](docs/models.md) and a **1280×720 H.264 MP4**. Input dimensions and model layout are fixed. There is no live camera backend.

```bash
MODEL=artifacts/a733/yolo26s_6_pcq_a733.nb
./build/a7z-yolo26s "$MODEL" traffic.mp4 detections.csv 0.4
```

The optional CSV path must be new. Omit it and the confidence threshold for a throughput-only run. The default threshold is 0.4. Summary counters go to stderr. Check the exit status before consuming a CSV because an interrupted run may leave partial rows.

```text
frame,class_id,confidence,x1,y1,x2,y2
```

Frame numbers start at 1. Coordinates are in original video pixels. Class IDs follow the zero-based COCO order. A frame without detections contributes to the reported frame count and has no CSV rows.

## Verify

On any C++17 development host with Make and Python 3, run the small synthetic tests without an SDK, video or NPU.

```bash
make test
python3 -m unittest discover -s tests
```

On the A7Z, compare all detection rows over repeated runs.

```bash
python3 tools/benchmark.py "$MODEL" traffic.mp4 --runs 3
```

If performance varies, check for other users of `/dev/vipcore` with `fuser /dev/vipcore`. If decoding fails, check `gst-inspect-1.0 avdec_h264` and the MP4 codec and dimensions. If the loader cannot find `libNBGlinker.so` or `libVIPhal.so`, check `ldd build/a7z-yolo26s` and the AArch64 library path.

## License

[MIT](LICENSE) for this repository's original code. Bring your own SDK, licensed model and video. Read [third-party terms](THIRD_PARTY.md) before distributing an application or model. See [contributing](CONTRIBUTING.md) for testing expectations.
