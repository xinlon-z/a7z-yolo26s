# 在 Radxa Cubie A7Z 上运行 YOLO26s

[English](README.md) · [快速开始](#快速开始) · [无头推流](docs/stream.md#中文指南) · [参考模型](models/README.md) · [性能记录](docs/benchmarks.md)

在全志 A733 NPU 上运行 YOLO26s，逐帧画框、标注类别与置信度，硬件编码为 720p H.265，再通过 RTSP/TCP 推送。6,000 帧文件长测中，板端稳定发送 **60 FPS**。

| 模式 | INT8 输入 | 实测 FPS | 入口 |
| --- | --- | ---: | --- |
| 方形参考模型 + CSV | 640×640 | 32.35 | `./run.sh` |
| [减少灰边 + CSV](docs/rect.md) | 640×384 | 60.75 | `./run-rect.sh` |
| [画框 + H.265 + RTSP + CSV](docs/stream.md#中文指南) | 640×384 | 不限速 60.65 | `./run-stream.sh` |

两种尺寸都保留 1280×720 视频缩放后的完整 640×360 画面。矩形版上下各减少 128 行灰边，检测结果与方形版有差异。仓库自带三份编译好的模型，只有推流功能需要 OpenCV 和 Cedar 编码库。

![繁忙路口第 202 帧，彩色框标出行人、汽车、公交车、自行车、信号灯和手提包](docs/assets/detections.png)

*第 202 帧，共 6 类目标。为便于阅读，图中展示置信度达到 0.55 的 19 个框。[查看默认阈值 0.40 下的全部 27 条记录](docs/assets/frame-202.csv)。视频来自 [SHOX ART](https://www.pexels.com/video/busy-city-intersection-with-pedestrians-crossing-33865608/)。*

## 快速开始

在[已准备好依赖](#板端环境)的 A7Z 上，进入仓库根目录。将 `ZOO` 指向 Model Zoo 解压目录的绝对路径。如果 VIPLite 头文件和库已安装在 `/usr/local`，可跳过第一行。

```bash
export ZOO=/实际路径/awnpu_model_zoo
./run.sh
./run.sh traffic.mp4 detections.csv
./run-rect.sh traffic.mp4 rect.csv
```

直接执行 `./run.sh` 会校验模型、编译程序并处理三帧合成测试图。看到 **NPU smoke test passed (3 frames)** 即通过。测试图没有真实物体，检测数为 0 属正常现象。

换成自己的 **1280×720 H.264 MP4** 文件，指定一个新 CSV 路径即可。用 `./run.sh traffic.mp4 preview.csv 0.55` 可采用预览图的阈值。程序输出坐标和分数，文档中的效果图由这些记录叠加绘制。

### 无头推流

先按[推流指南](docs/stream.md#中文指南)编译并启动支持发布的 RTSP 接收端。默认按 60 Hz 定时发送，改用 `max` 可测不限速吞吐量。

```bash
./run-stream.sh traffic.mp4 stream.csv rtsp://127.0.0.1:8554/traffic paced
```

30 FPS 的文件按 60 Hz 发送会以两倍速度播放。测试不含摄像头采集或物理显示刷新。

## 性能测试

![三种模型的检测吞吐量和无头推流长测](docs/assets/benchmark-zh.svg)

同一段 720p 视频，每个模型跑三轮，每轮 600 帧，取中位数。使用同一程序时，拼接优化让矩形模型从 **58.466 提升到 60.754 FPS（+3.9%）**。六轮矩形测试的 11,581 条检测记录逐行一致。与方形版相比，吞吐提升 **87.8%**，检测结果有变化。

推流数据来自此前的 6,000 帧长测。不限速平均 **60.648 FPS**，其中 100 个连续的 60 帧窗口有 6 个低于 60 FPS。发布版定时发送时，首末帧间平均 **60.000 FPS**，计入首帧等待为 **59.952 FPS**，接收端完整解码 6,000 帧。

[复测命令与校验值](docs/benchmarks.md) · [九轮原始记录](docs/benchmark-runs.txt) · [推流测试条件](docs/stream.md#中文指南)

<details>
<summary>640×640 历史基线、优化过程与各阶段耗时</summary>

![吞吐量从 16.37 提升至 32.17 FPS，提升 96.6%。两版均在 600 帧上输出 12,096 个检测框。](docs/assets/performance-zh.svg)

从 16.37 FPS 提升至 32.17 FPS，增幅 96.6%。基线是项目初版，使用 CPU 解码、NPU 推理和 OpenCV 后处理。处理全部 600 帧，初版单次用时 **36.66 秒**，优化后三次用时的中位数为 **18.65 秒**，**耗时减少 49.1%**。两版输出的 12,096 条检测记录在日志精度下完全一致。

提升率按整条流水线的原始耗时计算。计时包括文件播放、CPU 解码、预处理、NPU 推理、后处理和 CSV 写出，不含模型初始化、摄像头采集、显示或重新编码。[查看测试条件与校验值](docs/benchmarks.md)。

### 各阶段耗时

以下为包含 BGR 复制的历史数据。当前程序已改为直接映射视频缓冲区。

在 A7Z 上给优化版临时加入计时点，用同一段路口视频另跑三轮。下表汇总全部 1,800 帧，含每轮首帧。P95 表示 95% 的帧在该阶段的耗时不超过所列数值。

| 阶段 | 中位数 (ms) | P95 (ms) | 计时范围 |
| --- | ---: | ---: | --- |
| 取帧 | 0.737 | 0.952 | 从 GStreamer 拉取并复制 BGR 图像，含等待。H.264 在后台解码 |
| 预处理 | 0.885 | 1.193 | 一次完成两倍下采样和 BGR 转 RGB，写入已填充的输入区并刷新缓存 |
| 提交推理 | 0.025 | 0.036 | 绑定输入和 6 个输出，异步提交 VIPLite 任务 |
| **NPU 推理** | **30.333** | **30.549** | VIPLite 驱动报告的任务执行时间 |
| 主线程等待 | 23.020 | 24.276 | CPU 完成相邻帧工作后，在 `vip_wait_network` 内等待的时间 |
| 输出同步 | 0.012 | 0.020 | 使 6 个输出缓冲区的缓存失效并获取指针 |
| 后处理 | 5.948 | 7.121 | ARM NEON 扫描类别分数，计算置信度并还原原图坐标 |
| CSV 写入 | 0.120 | 0.244 | 将本帧检测结果写入缓冲区，不含文件关闭时的最终刷新 |

**各行耗时有重叠，不能直接相加。** NPU 处理当前帧时，CPU 同时处理上一帧的结果并准备下一帧。主线程等待时间与 NPU 推理重叠。

上方未加计时点的 **32.17 FPS** 对应平均每 **31.09 ms** 输出一帧。分段测试中，从 BGR 图像复制完成到同一帧后处理结束，延迟中位数为 **60.68 ms**，P95 为 **62.86 ms**。这段时间包含帧在流水线中的排队时间，取帧和 CSV 写入均不计入该帧延迟。

</details>

## 板端环境

需要可读写 `/dev/vipcore` 的 A733 Linux 镜像。按照 [Radxa 官方指南](https://docs.radxa.com/en/cubie/a7z/app-dev/npu-dev/model-zoo/model-zoo-download) 准备 VIPLite 2.0 头文件和匹配的 AArch64 运行库。在 Debian 上安装以下依赖。

```bash
sudo apt-get update
sudo apt-get install build-essential pkg-config libgstreamer1.0-dev \
  libgstreamer-plugins-base1.0-dev gstreamer1.0-plugins-base \
  gstreamer1.0-plugins-good gstreamer1.0-libav gstreamer1.0-tools
```

启动脚本从 `$ZOO/common/npuruntime/include` 和 `$ZOO/common/npuruntime/lib_linux_aarch64/A733` 查找依赖。也可单独设置 `VIP_INCLUDE` 和 `VIP_LIB`。更换 SDK 版本后，请在干净目录重新构建。

<details>
<summary>输出格式与自定义模型</summary>

CSV 按顺序记录帧号、COCO 类别编号、置信度，以及左上和右下角的原图像素坐标。帧号从 1 开始，类别从 0 开始。无目标帧没有 CSV 行，仍计入总帧数。程序异常退出时请丢弃不完整的输出。

```text
frame,class_id,confidence,x1,y1,x2,y2
```

默认置信度为 0.4。省略 CSV 路径即可只看吞吐量。如需替换模型，按[转换指南](docs/models.md) 生成六输出 NBG，用 `./build/a7z-yolo26s 自定义模型.nb traffic.mp4` 指定文件。手动运行时须确保动态库路径可用。

</details>

<details>
<summary>测试与排查</summary>

没有 NPU 也能运行 `make test` 和 `python3 -m unittest discover -s tests`。性能偏低时用 `fuser /dev/vipcore` 检查其他占用者。解码失败时用 `gst-inspect-1.0 avdec_h264` 检查插件。缺少动态库时用 `ldd build/a7z-yolo26s` 检查路径。

</details>

## 许可

含参考模型的整包按 [AGPL-3.0](LICENSE) 提供。独立使用原创程序及工具时，也可采用 [MIT](LICENSES/MIT.txt)。SDK、模型及预览素材的适用条款见[第三方声明](THIRD_PARTY.md)。
