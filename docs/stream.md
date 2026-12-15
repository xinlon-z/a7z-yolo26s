# Headless HEVC streaming on A733

[中文指南](#中文指南) · [Results](#measurements) · [Rectangular model](rect.md)

The optional publisher reads a 1280×720 H.264 MP4, detects each frame at 640×384, renders boxes with class names and confidence at 720p, and sends HEVC Main over RTSP/TCP. It also writes the detection CSV at threshold 0.40. Supply an RTSP server that accepts publishing, or use the FFmpeg listener below. This is a single file publisher without audio, camera input, reconnect logic or an always-on service.

![Frame 202 decoded from the A7Z RTSP stream](assets/stream-202.jpg)

*Frame 202, captured after RTSP reception at confidence 0.40. Source footage by [SHOX ART](https://www.pexels.com/video/busy-city-intersection-with-pedestrians-crossing-33865608/). Labels can overlap in crowded areas.*

## Build

Start with [the board setup](../README.md#board-setup). This path also needs the board image's Cedar headers and libraries (vencoder, MemAdapter, VE and cdc_base), libyuv.so.0, FFmpeg development files and the vendor OpenCV 4.9 static distribution with its third-party archives. Test hardware used VIPLite 2.0.3.2-AW and the Model Zoo A733 runtime. The OpenCV build uses the legacy libstdc++ ABI. The detection-only targets have no new library dependencies.

```bash
sudo apt install libavformat-dev libavcodec-dev libavutil-dev libyuv-dev
export ZOO=/absolute/path/to/awnpu_model_zoo
export CV=/absolute/path/to/opencv-4.9.0-aarch64-linux-sunxi-glibc
export VIP_INCLUDE="$ZOO/common/npuruntime/include"
export VIP_LIB="$ZOO/common/npuruntime/lib_linux_aarch64/A733"
make -j2 stream
```

The encoder process needs access to VIPCore, Cedar and DMA heaps. Prefer running both processes as an ordinary user. If Cedar is restricted to root, the tested fallback is to prefix the launcher command with `A7Z_SUDO_ENCODER=1`. Use only with a trusted build. This runs the encoder executable under sudo for hardware setup, then drops supplementary groups and switches to the invoking UID/GID before opening model, video or CSV files. The publisher stays unprivileged. Sudo may discard LD_LIBRARY_PATH, so check that the VIPLite runtime is available on the system library path. No device permissions are changed.

## Receive and publish

For a private test, run this on the receiving computer in one terminal. Keep it open. The SSH reverse tunnel exposes only a loopback port on the board.

```bash
ssh -N -o ExitOnForwardFailure=yes -R 127.0.0.1:18554:127.0.0.1:18554 USER@BOARD
```

In another terminal on the receiver, start FFmpeg first. Use a fresh filename per run.

```bash
ffmpeg -nostdin -rtsp_flags listen -rtsp_transport tcp \
  -i rtsp://127.0.0.1:18554/test -map 0:v -c copy received.mkv
```

On the board, run one command per listener. Replace the URL when using a separate RTSP server. Each run requires a new CSV path.

```bash
./run-stream.sh traffic.mp4 paced.csv rtsp://127.0.0.1:18554/test paced
# Restart the receiver before the next test
./run-stream.sh traffic.mp4 max.csv rtsp://127.0.0.1:18554/test max
```

Check the received file after the sender exits. Compare the decoded count to `sent` and check for decoding errors. Close the SSH tunnel with Ctrl+C.

```bash
ffprobe -v error -count_frames -show_entries stream=codec_name,width,height,nb_read_frames received.mkv
```

## Measurements

Two VIPLite networks allow the next frame to queue before waiting for the previous one. A bounded worker queue applies backpressure. The worker caches rendered labels and converts BGR directly into the Cedar encoder's I420 buffers. Only compressed packets cross the pipe. HEVC targets 6 Mbps with a 60-frame keyframe interval.

The [traffic clip](benchmarks.md) was repeated ten times without re-encoding. Each run processed 6,000 frames and 115,810 boxes. After adjusting the frame numbers, every repetition matched the 600-frame rectangular reference CSV. The following figures are from the optimization runs before packaging.

| Mode | Sender result | Verification |
| --- | --- | --- |
| max | 60.648 FPS over 98.931 s | 10 consecutive 600-frame windows ranged from 60.469 to 60.812 FPS. Six of 100 shorter 60-frame windows fell below 60 FPS. |
| paced (default) | 60.000 FPS between first and last writes, 59.961 FPS including startup after RTSP negotiation | 6,000 decoded frames. Send interval median 16.665 ms, P95 17.098 ms. Mac decoder output P95 21.46 ms and maximum 61.75 ms. |

**Packaged build verification.** The integrated launcher sent 600 frames at 60.715 FPS in max mode. In paced mode, the receiver decoded all 6,000 frames with zero decoder errors. The sender measured 60.000 FPS between first and last writes and 59.952 FPS including the initial 95.83 ms wait. All 115,810 detection rows matched the rectangular reference after correcting frame numbers.

Both modes timestamp the stream at 60 Hz. A 30 FPS file plays at double speed. The paced mode adds 33.33 ms of initial buffering and then targets absolute send deadlines. The sender reports `fps` from completion of RTSP setup to the last write and `steady_fps` from the first to last write. Neither measures camera-to-display latency. During testing, FFmpeg reported session teardown warnings at EOF. All frames decoded. A new source, network or load may change the results.

## 中文指南

推流使用 640×384 优化模型，逐帧处理 1280×720 H.264 MP4。板端绘制抗锯齿检测框、类别和置信度，写出阈值 0.40 的 CSV，使用 Cedar 硬编 H.265，再以 RTSP/TCP 推送。程序只发布一路文件视频，不提供 RTSP 服务端、音频、摄像头输入或自动重连。

1. 先完成[板端环境配置](../README.zh-CN.md#板端环境)，再按[编译命令](#build)设置路径并运行 `make -j2 stream`。需要板载 Cedar 编码头文件和库、全志 OpenCV 4.9 静态包、libyuv 和 FFmpeg 开发库。
2. 按[接收与推流](#receive-and-publish)的顺序在接收机建立 SSH 隧道、启动 FFmpeg，再在板端运行 `./run-stream.sh`。已有允许推送的 RTSP 服务时可以直接填其地址。每次使用新的 CSV 路径。
3. 默认以普通用户运行。若仅 root 能访问 Cedar，在可信构建上可使用 `A7Z_SUDO_ENCODER=1 ./run-stream.sh traffic.mp4 out.csv rtsp://127.0.0.1:18554/test paced`。仅编码程序以 sudo 初始化硬件，随后切回原用户。此时 VIPLite 需在系统库搜索路径中。不要以 root 运行整个脚本。
4. 默认 `paced` 在首帧就绪后缓冲约 33 ms，按 60 Hz 定时发送。`max` 用于测吞吐量。两种模式均以 60 Hz 写入时间戳，30 FPS 素材会两倍速播放。测试结束后用上面的 ffprobe 命令核对解码帧数，并关闭临时隧道。

长测使用同一段 600 帧路口视频连续拼接十次。不限速发送平均 60.65 FPS。定时模式首末帧间平均 60.00 FPS，计入握手后首帧等待为 59.96 FPS。接收端仍有调度和网络抖动，详见[测试记录](#measurements)。未验证真实摄像头输入或屏幕刷新。

发布版复测中，不限速模式 600 帧达到 60.715 FPS。定时发送 6,000 帧，首末帧间为 60.000 FPS，计入首帧等待后为 59.952 FPS，接收端解码无错误，115,810 条检测记录与矩形版参考输出一致。
