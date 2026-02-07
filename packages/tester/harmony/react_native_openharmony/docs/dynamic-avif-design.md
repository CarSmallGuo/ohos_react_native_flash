# Dynamic AVIF Design (Pure PixelMap Path)

## 1. 目标

在 RNOH 中支持 AVIF（含动态 AVIF）时，采用“组件内按帧解码并持续更新 PixelMap”的路径，不走 URI 文件轮换。

## 2. 为什么不是 URI 驱动动画

- URI 驱动需要频繁落盘（A/B 文件）和重复触发 `ImageSource` 映射更新，I/O 开销高。
- 渲染链路绕远：解码 RGBA -> 打包 PNG -> 再由 `Image` 解码显示。
- 对动态 AVIF 来说，最直接的路径是：解码器输出 RGBA，组件直接创建并替换 `PixelMap`。

## 3. 最终架构

### 3.1 C++ / Fabric 层职责（最小变更）

- 新增 `AVIFImage` 组件描述符并注册：
  - `ComponentDescriptors/AVIFImageComponentDescriptor.h`
  - `RNOHCorePackage.h` 中注册 descriptor provider 与 binder
- 不在 C++ 做 AVIF 解码和帧调度。

### 3.2 ArkTS 层职责（核心实现）

- `RemoteImageLoader/AvifHybridDecoder.ts`
  - 封装 `CJAvifDecoder` 为 `AvifAnimatedDecoder`
  - 暴露：
    - `createAvifAnimatedDecoder(bytes)`
    - `decodeFrame(index)`
    - `getAnimatedInfo()`
    - `release()`

- `components/AVIFImage/AVIFImage.ets`
  - 读取 `source.uri`
  - 加载字节（`data:` / `http(s)` / `asset://` / `file://`）
  - 创建 `AvifAnimatedDecoder`
  - 按 `frameDurations` 调度 `nthFrameffi`
  - 每帧 `image.createPixelMap(rgba)` 并替换当前 `PixelMap`
  - 在组件销毁/源切换时释放 `PixelMap`、定时器和 decoder

## 4. 渲染调用栈

1. JS 侧渲染 `AVIFImage`（native component）
2. Fabric 创建 `AVIFImage` ShadowNode（C++）
3. ArkTS `RNAVIFImage` 收到 `source.uri`
4. `AvifAnimatedDecoder` 调 `avif-ffi` 解码当前帧 RGBA
5. `image.createPixelMap` 生成帧 `PixelMap`
6. ArkUI `Image(pixelMap)` 显示，并按帧替换

## 5. 与普通 Image 的边界

- 普通 `Image` 仍走原有 `RemoteImageLoader`。
- `RemoteImageLoader` 中 AVIF fallback 仅做静态首帧解码，不承担动态播放。
- 动态 AVIF 由 `AVIFImage` 组件处理。

## 6. 资源与性能策略

- 每次帧切换释放上一帧 `PixelMap`。
- `aboutToDisappear`/source 变化时立即 `release()` decoder。
- 使用 `frameDurations` 做最小 16ms 保护，避免 0 间隔忙循环。
- 通过 generation token 避免异步回调覆盖新 source。

## 7. 当前代码状态

- 已具备纯 PixelMap 动态 AVIF 播放能力（`AVIFImage`）。
- 已移除 URI 动画所需的 `isAnimated` 消息协议扩展。
- 现有实现重点在 ArkTS，因为 `avif-ffi` HAR 能力本身就在 ArkTS 侧。
