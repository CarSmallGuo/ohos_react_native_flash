# React Native for OpenHarmony SDK 版本兼容性说明

## 概述

本项目支持多个 targetSdkVersion，不同 SDK 版本下部分 RN 特性能力有所不同。为确保应用的兼容性和功能完整性，请根据项目需求选择合适的 SDK 版本配置。

## 版本配置建议

### 新项目

对于新创建的项目，建议使用以下配置以获得最新特性和最佳性能：

```json5
{
  "compatibleSdkVersion": "5.0.0(12)",
  "targetSdkVersion": "6.0.0(20)"
}
```

**说明：**
- `compatibleSdkVersion`: 应用兼容的最低 SDK 版本，设置为 5.0.0(12) 可确保在 API 12 及以上版本的设备上运行
- `targetSdkVersion`: 应用目标 SDK 版本，设置为 6.0.0(20) 可使用最新的 API 特性