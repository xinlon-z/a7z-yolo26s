# YOLO26s 640×384 · A7Z 720p 对照实验

沿用原始 YOLO26s 权重，重新导出 ONNX，并用相同的 12 张样本重新校准 INT8 PCQ。无需重训。两个版本均将 1280×720 逐帧缩放为 640×360，灰色填充值为 114。上下各去掉 128 行灰边，没有裁剪画面。检测框坐标映射回 1280×720。

在[准备好运行环境](../README.zh-CN.md#板端环境)的 A7Z 上，选用未占用的 CSV 文件名。

```bash
./run-rect.sh
./run-rect.sh traffic.mp4 rect.csv
./run.sh traffic.mp4 square.csv
```

原版与矩形版各自校验模型和编译程序。矩形版输出网格为 80×48、40×24、20×12。运行 `make build/test-rect && ./build/test-rect` 验证预处理、坐标还原和帧顺序。

| 640×384 | 帧数 | 检测框 | 总耗时 (ms) | FPS |
|---|---:|---:|---:|---:|
| 第 1 轮 | 600 | 11,581 | 10,390.769 | 57.744 |
| 第 2 轮 | 600 | 11,581 | 10,378.508 | 57.812 |
| 第 3 轮 | 600 | 11,581 | 10,373.112 | 57.842 |
| 启动脚本复核 | 600 | 11,581 | 10,325.462 | 58.109 |

与[发布版基准](benchmarks.md)使用相同 MP4、阈值 0.40 和计时范围，包含软件解码及 CSV 写出。前三轮中位吞吐量提升 79.7%。同场复核方形版为 32.244 FPS。四轮矩形版的 CSV 一致，去掉表头的 SHA-256 为 `dce9d1ba325bf954ce1a88f493d24a4affab70ac4aad43f7d255430765c37257`。

按同帧同类、IoU 从高到低且至少 0.5 做一对一匹配，原版 12,096 个框中匹配 10,544 个。原版独有 1,552 个，新版独有 1,037 个。两版每帧都有检测。视频没有人工标注，匹配率无法判断漏检率或 mAP。此处 FPS 是文件处理吞吐量，未测摄像头或显示。

## Rebuild

Follow [the conversion guide](models.md) using `tools/export384.py` in place of `tools/export.py`. Use a separate output directory. The compiler emits the same default filename for both shapes. Store the rectangular graph as `models/yolo26s_6_384_pcq_a733.nb` and check `models/SHA256SUMS.rect`. The ONNX digest was `5bb21b038ff97e9901967d17a7267fe3616b11e95da146d525efe65f01caf130`. The [model license](../models/README.md#model-license) covers both versions.
