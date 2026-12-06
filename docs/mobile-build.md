# Format2Others 移动端交叉编译指南（Android / iOS）

`Format2Others` 在架构设计阶段即面向「桌面 + 移动端」预留了全端演进能力：

1. **核心引擎解耦（`libf2o_core`）**：纯 C++20 静态库，零 Qt / 零桌面系统 API 依赖；
2. **路径与存储抽象（`core/include/f2o/platform/path_provider.hpp`）**：独立封装输出目录与临时暂存文件逻辑，便于在移动端对接 Android SAF / iOS App Sandbox；
3. **响应式 Qt Quick / QML 界面**：当窗口宽度 `< 900px` 时自动切换为移动端单栏布局 + 底部 `MobileNavBar`（`任务队列 / 格式与参数 / 标签与封面`）；
4. **CMake 交叉编译入口**：顶层 `CMakeLists.txt` 已提供 `if(ANDROID OR IOS)` 分支，通过 `-DFFMPEG_ROOT` 直接链接目标架构预编译 FFmpeg 库。

---

## 1. Android 构建步骤（arm64-v8a / armeabi-v7a）

### 前置环境
- Qt 6.4+（通过 Qt Online Installer 安装 **Qt for Android**）
- Android Studio + Android SDK + Android NDK（推荐 NDK r26+）
- JDK 17

### 步骤 A：交叉编译 FFmpeg 6.1 for Android
准备目标 ABI（例如 `arm64-v8a`）的 FFmpeg 动态/静态库，并安装到统一目录（例如 `$HOME/ffmpeg-android-arm64`），目录结构包含 `include/` 与 `lib/`（含 `libavformat`, `libavcodec`, `libavfilter`, `libswscale`, `libswresample`, `libavutil`）：

```bash
export NDK=/path/to/android-ndk
export TOOLCHAIN=$NDK/toolchains/llvm/prebuilt/linux-x86_64
export API=26

./configure \
  --prefix=$HOME/ffmpeg-android-arm64 \
  --target-os=android \
  --arch=aarch64 \
  --enable-cross-compile \
  --cc=$TOOLCHAIN/bin/aarch64-linux-android${API}-clang \
  --cxx=$TOOLCHAIN/bin/aarch64-linux-android${API}-clang++ \
  --ar=$TOOLCHAIN/bin/llvm-ar \
  --nm=$TOOLCHAIN/bin/llvm-nm \
  --ranlib=$TOOLCHAIN/bin/llvm-ranlib \
  --strip=$TOOLCHAIN/bin/llvm-strip \
  --enable-shared --disable-static --disable-programs --disable-doc \
  --enable-jni --enable-mediacodec
make -j$(nproc) && make install
```

### 步骤 B：使用 Qt CMake 配置并打包 APK/AAB
```bash
/path/to/Qt/6.x/android_arm64_v8a/bin/qt-cmake \
  -S . -B build/android-arm64 \
  -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DF2O_BUILD_CLI=OFF \
  -DF2O_BUILD_TESTS=OFF \
  -DFFMPEG_ROOT=$HOME/ffmpeg-android-arm64 \
  -DANDROID_SDK_ROOT=/path/to/android-sdk \
  -DANDROID_NDK_ROOT=/path/to/android-ndk

cmake --build build/android-arm64 --target apk -j
```

> **Android 存储权限与大文件提示**
> - Android 11+ 建议使用 Qt `FileDialog` 通过系统文档选择器（SAF）选取文件，并将 `content://` URI 拷贝或通过 `ParcelFileDescriptor` 映射到应用私有缓存目录供 `libavformat` 读取；
> - 移动端 CPU 功耗受限，推荐默认开启 **智能无损直通（Smart Remux）** 或启用 Android `MediaCodec` 硬件编解码。

---

## 2. iOS 构建步骤（需要 macOS + Xcode）

### 前置环境
- macOS + Xcode 15+
- Qt 6.4+（安装 **Qt for iOS**）
- 预编译的 iOS `arm64` 静态版 FFmpeg（建议开启 `--enable-videotoolbox` 以获得 Apple 硬件编解码加速）

### 配置与生成 Xcode 工程
```bash
/path/to/Qt/6.x/ios/bin/qt-cmake \
  -S . -B build/ios \
  -G Xcode \
  -DF2O_BUILD_CLI=OFF \
  -DF2O_BUILD_TESTS=OFF \
  -DFFMPEG_ROOT=$HOME/ffmpeg-ios-arm64
```
随后用 Xcode 打开 `build/ios/Format2Others.xcodeproj`，配置签名 Team 并在真机运行或归档分发。
