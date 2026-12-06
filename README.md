# Format2Others

[![CI](https://github.com/Amakurai/Format2Others/actions/workflows/ci.yml/badge.svg)](https://github.com/Amakurai/Format2Others/actions/workflows/ci.yml)

**现代 C++20 + FFmpeg 6.1 底层 C API + Qt 6 (Qt Quick / QML)** 跨平台音视频格式转换与音频提取工作台。

全量音视频管线直接基于 `libavformat` / `libavcodec` / `libavfilter` / `libswscale` / `libswresample` 自主封装（**零命令行子进程调用**），采用 **RAII 零泄漏资源管理**、**多线程并发调度池** 与 **MVVM 响应式原生界面**（桌面双栏 + 移动窄屏自适应）。

---

## 核心特性

- **三大场景全覆盖**：视频转格式（MP4 / MKV / MOV / WebM / AVI）、音频转格式（M4A / MP3 / FLAC / WAV / Opus / OGG）、视频提取音频。
- **智能无损直通（Smart Remux）**：基于 `libavformat` / `libavcodec` 探测源流与目标容器兼容性；兼容时自动执行包级流拷贝（含 `codec_tag` 清理、`+faststart` 与 PTS/DTS 归零），跳过重编码实现 **秒级完成 + 零画质/音质损失**，并支持混合模式（单流直通 + 单流重编码）。
- **场景化预设与进阶参数**：内置 10 套精选预设，支持分辨率缩放（Lanczos + 偶数宽高对齐）、帧率转换、CRF / ABR / VBV 码率控制、软/硬件编码器自动探测（NVENC / VideoToolbox / QSV / VA-API / x264 / x265 / VP9）、采样率与声道混音、以及基于 `libavfilter` 的 **EBU R128 响度标准化（`loudnorm`）**。
- **基础预处理管线**：
  - **起止时间裁剪**：Keyframe Seek + 帧级精确裁剪与时间戳归零；
  - **去除视频原声**：一键剥离音轨输出静音视频；
  - **按目标文件大小压缩**：自适应音视频码率预算算法 + 内存级 **2-Pass 编码**，精准命中目标体积。
- **音频元数据与封面管理**：跨容器读写标签（ID3v2 / Vorbis Comment / MP4 Atoms），支持从视频任意时间点实时抽帧预览（`libswscale` + `MJPEG`）并内嵌为标准封面流（`AV_DISPOSITION_ATTACHED_PIC`）。
- **并发任务调度引擎**：基于 C++20 `std::jthread` + `std::stop_token` 实现多任务并发池、运行中随时取消并自动清理暂存文件、实时倍速/进度/ETA 计算与失败重试。

> **说明**：本项目面向标准及无加密的音视频格式处理，不包含绕过或破解第三方音乐平台 DRM 加密格式的功能。

---

## 系统架构

```mermaid
flowchart TD
    UI["Qt 6 Quick / QML 响应式界面 (app/qml)<br/>桌面双栏工作台 / 移动窄屏 TabBar"]
    VM["Qt MVVM 桥接层 (app/bridge)<br/>AppController / TaskListModel / CoverImageProvider"]
    CLI["f2o-cli 命令行工具 (cli/)"]
    SCHED["TaskScheduler<br/>(C++20 std::jthread 线程池 + stop_token)"]
    PROBE["MediaProber &amp; CodecCapabilityDetector"]
    PLAN["SmartPlanner<br/>(无损直通矩阵 + 目标体积码率预算)"]
    REMUX["RemuxPipeline (零重编码直通)"]
    TRANS["TranscodePipeline (Decode -> FilterGraph -> AudioFifo -> Encode -> Mux)"]
    COVER["CoverExtractor &amp; MetadataHelper"]
    RAII["FFmpeg 6.1 RAII 封装层 (libavformat / libavcodec / libavfilter / libswscale / libswresample)"]

    UI <--> VM
    VM --> SCHED
    VM --> PROBE
    VM --> COVER
    CLI --> SCHED
    SCHED --> PLAN
    PLAN --> REMUX
    PLAN --> TRANS
    REMUX --> COVER
    TRANS --> COVER
    PROBE --> RAII
    REMUX --> RAII
    TRANS --> RAII
    COVER --> RAII
```

---

## 快速构建与测试（Ubuntu 24.04 / Linux）

### 1. 安装依赖
```bash
sudo apt-get update && sudo apt-get install -y \
  cmake ninja-build g++ pkg-config \
  ffmpeg libavformat-dev libavcodec-dev libavcodec-extra libavfilter-dev libswresample-dev libswscale-dev libavutil-dev \
  qt6-base-dev qt6-declarative-dev qml6-module-qtquick qml6-module-qtquick-window \
  qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-dialogs \
  qml6-module-qtquick-templates qml6-module-qtqml qml6-module-qtqml-models \
  qml6-module-qtqml-workerscript qml6-module-qtcore qt6-qpa-plugins qt6-svg-dev \
  libgtest-dev nlohmann-json3-dev libspdlog-dev
```

### 2. 编译 Release 版本并运行全部测试
```bash
cmake --preset release
cmake --build --preset release -j
ctest --preset release --output-on-failure
```

### 3. 运行 ASan + LSan + UBSan 内存零泄漏验证
```bash
cmake --preset asan-ubsan
cmake --build --preset asan-ubsan -j
ASAN_OPTIONS=detect_leaks=1 ctest --preset asan-ubsan --output-on-failure
```

### 4. 运行 GUI 与 CLI
```bash
# 启动 Qt 6 桌面客户端
./build/release/app/Format2Others

# CLI 探测编码器与媒体信息
./build/release/cli/f2o-cli capabilities
./build/release/cli/f2o-cli probe input.mkv

# CLI 智能无损直通封装 (MKV -> MP4)
./build/release/cli/f2o-cli convert input.mkv -o output.mp4

# CLI 视频提取 MP3 + 从第 3 秒抽帧作 ID3 封面 + 写入标签
./build/release/cli/f2o-cli convert video.mp4 -o song.mp3 \
  --mode video2audio --abitrate 320 --cover-time 3.0 \
  --title "My Track" --artist "Artist"

# CLI 裁剪 + 2-Pass 按目标体积压缩至 10 MB
./build/release/cli/f2o-cli convert input.mp4 -o compact.mp4 \
  --no-remux --start 5.0 --end 35.0 --target-size-mb 10.0
```

移动端（Android / iOS）交叉编译说明请参见 [docs/mobile-build.md](docs/mobile-build.md)。
