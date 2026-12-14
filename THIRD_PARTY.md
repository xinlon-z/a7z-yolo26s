# External components

The [MIT license](LICENSE) covers the original code and documentation in this repository. Obtain the following separately under their own terms.

| Component | How it is used |
| --- | --- |
| [Allwinner Model Zoo and A733 tooling](https://docs.radxa.com/en/cubie/a7z/app-dev/npu-dev/model-zoo/model-zoo-download) | The board needs VIPLite headers and runtime libraries. The conversion script uses an external copy of the Model Zoo wrappers, configuration and calibration data. The vendor SDK, image, headers, calibration images and libraries are excluded. |
| [Ultralytics YOLO26](https://docs.ultralytics.com/models/yolo26/) | Optional export tooling uses the Ultralytics package and user-supplied weights. Consult [Ultralytics licensing](https://www.ultralytics.com/license) for its AGPL-3.0 and Enterprise options before using or distributing models or a combined application. |
| [GStreamer](https://gstreamer.freedesktop.org/documentation/frequently-asked-questions/licensing.html) | The program links to GStreamer and loads installed plugins including libav. Check the licenses of your installed plugins and codecs before redistributing binaries. |
| [Test video by SHOX ART](https://www.pexels.com/video/busy-city-intersection-with-pedestrians-crossing-33865608/) | A 720p excerpt was used for timing. Supply your own licensed footage. |

The release contains no pretrained weights, exported graphs, compiled NBG files, executables or footage. No rights in those artifacts are granted by this project's license. Review the applicable terms separately for deployment. This project is independent of the vendors.
