# YOLO26s 640×384 · A7Z 720p 对照实验

沿用原始 YOLO26s 权重，重新导出 ONNX，并用相同的 12 张样本重新校准 INT8 PCQ。无需重训。两个版本均将 1280×720 逐帧缩放为 640×360，灰色填充值为 114。上下各去掉 128 行灰边，没有裁剪画面。检测框坐标映射回 1280×720。

在[准备好运行环境](../README.zh-CN.md#板端环境)的 A7Z 上，选用未占用的 CSV 文件名。

```bash
./run-rect.sh
./run-rect.sh traffic.mp4 rect.csv
./run.sh traffic.mp4 square.csv
```

原版与矩形版各自校验模型和编译程序。矩形版输出网格为 80×48、40×24、20×12。运行 `make build/test-rect && ./build/test-rect` 验证预处理、坐标还原和帧顺序。

## 60 FPS 版本

`./run-rect.sh` 默认使用拼接优化版。运行 `A7Z_RECT_ORIGINAL=1 ./run-rect.sh traffic.mp4 original.csv` 可用同一程序测试原矩形模型。方形模型仍使用 `./run.sh`。

| 600 帧文件测试 | FPS |
|---|---:|
| 原矩形模型和原程序，历史中位数 | 57.81 |
| 只映射视频缓冲区，单次 | 58.47 |
| 只优化拼接，单次 | 60.12 |
| 两项合并，开发版连续五轮 | 60.732、60.844、60.738、60.865、60.885 |
| 最终启动脚本连续三轮 | 60.829、60.754、60.809 |

最终三轮中位数 **60.81 FPS**，较历史中位数增加约 **5.2%**。八轮每轮均输出 11,581 个框，CSV 与原矩形版逐字节一致。该结论仅覆盖这段视频。文件吞吐量不保证实时采集每帧都能在 16.67 ms 内完成。

- **算子**。在校准后改写 8 个拼接节点。若前两路输入按原顺序完整拼回同轴拆分的两半，直接接入拆分前的张量。保留分支消费者和原量化表。编译后的 TensorCopy 从 17 个降至 7 个，部分工作转移到 ConcatLayer。
- **CPU 内存访问**。映射 GStreamer 的 BGR 样本，在解除映射前完成预处理。去掉应用层每帧 2,764,800 字节的显式复制。GStreamer 内部仍可能合并缓冲区。按 60 FPS 估算，省去的复制对应约 332 MB/s 的逻辑读写。
- **NPU 计数**。固定同一输入，各跑 12 次，去掉前 3 次。关闭逐层记录时，驱动推理中位数从 16.431 ms 降至 15.802 ms。单独开启 NPD v2 逐层记录，按每条 128 字节记录的 0x28 和 0x38 两个小端 64 位字段估算，读量从 48.34 降至 45.39 MB/帧，写量从 15.70 降至 13.09 MB/帧，合计下降约 8.7%。字段含义根据已知张量大小推断，无法由此确定整机 DDR 利用率。两类流量不可直接相加。
- **未采用的实验**。额外对齐拆分前后的量化参数达到 61.565 FPS，但输出变为 11,644 个框。

## 原矩形模型的历史测试

| 640×384 | 帧数 | 检测框 | 总耗时 (ms) | FPS |
|---|---:|---:|---:|---:|
| 第 1 轮 | 600 | 11,581 | 10,390.769 | 57.744 |
| 第 2 轮 | 600 | 11,581 | 10,378.508 | 57.812 |
| 第 3 轮 | 600 | 11,581 | 10,373.112 | 57.842 |
| 启动脚本复核 | 600 | 11,581 | 10,325.462 | 58.109 |

与[发布版基准](benchmarks.md)使用相同 MP4、阈值 0.40 和计时范围，包含软件解码及 CSV 写出。前三轮中位吞吐量提升 79.7%。同场复核方形版为 32.244 FPS。四轮矩形版的 CSV 一致，去掉表头的 SHA-256 为 `dce9d1ba325bf954ce1a88f493d24a4affab70ac4aad43f7d255430765c37257`。

按同帧同类、IoU 从高到低且至少 0.5 做一对一匹配，原版 12,096 个框中匹配 10,544 个。原版独有 1,552 个，新版独有 1,037 个。两版每帧都有检测。视频没有人工标注，匹配率无法判断漏检率或 mAP。此处 FPS 是文件处理吞吐量，未测摄像头或显示。

## Rebuild

Follow [the conversion guide](models.md) using `tools/export384.py` in place of `tools/export.py`. Use a separate output directory. The compiler emits the same default filename for both shapes. For the original rectangular build, store the graph as `models/yolo26s_6_384_pcq_a733.nb` and check `models/SHA256SUMS.rect`. The ONNX digest was `5bb21b038ff97e9901967d17a7267fe3616b11e95da146d525efe65f01caf130`. The [model license](../models/README.md#model-license) covers all three graphs. For the optimized build, add `-e A7Z_FOLD_SPLIT=1` to the Docker run options and select a fresh output directory. The wrapper runs `tools/fold_split.py` after calibration. Save the result as `models/yolo26s_6_384_join_pcq_a733.nb` and compare with `models/SHA256SUMS.join`.
