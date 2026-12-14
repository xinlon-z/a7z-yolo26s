# a7z-yolo26s

[English](README.md) · [模型转换](docs/models.md) · [实测记录](docs/benchmarks.md)

在 Radxa Cubie A7Z 的全志 A733 NPU 上运行 **YOLO26s 640×640 INT8 PCQ**。输入为 1280×720 的 H.264 MP4 文件，逐帧检测，可输出 CSV。

在一块 A7Z 上连续跑三轮，每轮 600 帧，吞吐量中位数为 **32.17 FPS**。计时包含解码、预处理、推理、后处理和 CSV 写出，不含模型初始化、摄像头采集、显示和重新编码。

## 准备环境

板端需要能访问 `/dev/vipcore` 的 Linux 镜像、VIPLite 2.0、GStreamer 和 C++17 编译器。按 [Radxa 官方指南](https://docs.radxa.com/en/cubie/a7z/app-dev/npu-dev/model-zoo/model-zoo-download) 准备 A733 对应的 Model Zoo。以下命令适用于 Debian，在仓库根目录执行。

```bash
sudo apt-get update
sudo apt-get install build-essential pkg-config python3 libgstreamer1.0-dev \
  libgstreamer-plugins-base1.0-dev gstreamer1.0-plugins-base \
  gstreamer1.0-plugins-good gstreamer1.0-libav gstreamer1.0-tools

export ZOO=/实际路径/awnpu_model_zoo
export VIP_INCLUDE="$ZOO/common/npuruntime/include"
export VIP_LIB="$ZOO/common/npuruntime/lib_linux_aarch64/A733"
export LD_LIBRARY_PATH="$VIP_LIB${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
make -j2
```

如果板上 `/usr/local/lib` 已安装匹配的 VIPLite 库，只需设置 `VIP_INCLUDE`。板端无需安装 PyTorch 或 OpenCV。

## 模型和检测

用 [转换指南](docs/models.md) 中的 `tools/export.py` 导出六路 ONNX，再在 x86-64 的全志容器中运行 `tools/convert.sh`。将生成的 NBG 复制到板端。单输出模型不能直接使用。

```bash
MODEL=artifacts/a733/yolo26s_6_pcq_a733.nb
./build/a7z-yolo26s "$MODEL" traffic.mp4 detections.csv 0.4
python3 tools/benchmark.py "$MODEL" traffic.mp4 --runs 3
```

CSV 路径必须是新文件。省略最后两个参数可只看吞吐量。默认置信度阈值为 0.4。CSV 按顺序记录从 1 开始的帧号、从 0 开始的 COCO 类别编号、置信度，以及原视频像素坐标系中的左上和右下角。无目标帧没有 CSV 行，仍计入总帧数。程序异常退出时请丢弃不完整的输出。

## 实现与限制

- GStreamer 在进程内用 CPU 解码。固定输入为 720p H.264 MP4，暂不支持摄像头和其他分辨率。
- 将 2 倍下采样和 BGR 转 RGB 合并，直接写入模型输入。640×360 图像上下各填充 140 行，填充值为 114。
- 一个网络交替使用两套缓冲区。NPU 处理当前帧时，CPU 用 NEON 读取上一帧结果并准备下一帧输入。结束时排空最后一帧。
- `make test` 和 `python3 -m unittest discover -s tests` 可在没有 NPU 的主机上运行。性能偏低时先用 `fuser /dev/vipcore` 检查其他占用者。解码失败时用 `gst-inspect-1.0 avdec_h264` 检查插件。

项目原创代码采用 [MIT 许可](LICENSE)。仓库不含权重、NBG、SDK 或测试视频。部署及再分发前请核对[第三方条款](THIRD_PARTY.md)。
