# Licenses and attribution

The model-inclusive distribution is provided under [AGPL-3.0](LICENSE). The original C++ runner, scripts and tests are also offered separately under [MIT](LICENSES/MIT.txt). No MIT grant extends to the model, vendor components or third-party imagery. This project is independent of the vendors.

## In the repository

- [YOLO26s reference model](models/README.md). Converted from [Ultralytics](https://github.com/ultralytics/ultralytics/tree/v8.4.0) pretrained weights. See the [model card](models/README.md) for source, modifications and the rebuild path, and [Ultralytics licensing](https://www.ultralytics.com/license) for the upstream terms.
- [Annotated preview](docs/assets/detections.png). Frame 202 of the benchmark clip, based on [Busy City Intersection with Pedestrians Crossing by SHOX ART](https://www.pexels.com/video/busy-city-intersection-with-pedestrians-crossing-33865608/). The underlying footage is subject to the [Pexels license](https://www.pexels.com/license/). The overlay shows a subset of actual A7Z detections. The original video is excluded.
- [Smoke clip](tests/smoke.mp4). Three synthetic frames generated using FFmpeg's testsrc2 filter. The [generator](tests/generate-smoke.sh) requires FFmpeg with libx264. Neither tool is bundled.

- [RTSP capture](docs/assets/stream-202.jpg). Frame 202 from the same SHOX ART clip, decoded after hardware encoding with the rectangular model overlays.

## Obtain separately

- [Allwinner Model Zoo and A733 tooling](https://docs.radxa.com/en/cubie/a7z/app-dev/npu-dev/model-zoo/model-zoo-download). The runner uses external VIPLite headers and runtime libraries. Rebuilding the NBG also requires vendor tooling and calibration data. Review their terms before redistribution.
- [GStreamer](https://gstreamer.freedesktop.org/documentation/frequently-asked-questions/licensing.html). The runner links to GStreamer and uses local plugins including libav. Check the terms of installed plugins and codecs before distributing a binary.
- The optional streaming build uses the board's Cedar encoder libraries, vendor OpenCV 4.9, libyuv and FFmpeg libraries. These dependencies and their headers are not bundled. See [streaming setup](docs/stream.md).
