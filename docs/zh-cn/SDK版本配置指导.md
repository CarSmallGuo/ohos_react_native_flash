# React Native for OpenHarmony SDK 版本配置说明

### 新项目

新创建的项目需要使用以下配置：

```json5
{
  "compatibleSdkVersion": "5.0.0(12)",
  "targetSdkVersion": "6.0.0(20)"
}
```

- `compatibleSdkVersion`：应用运行所需的最低 SDK 版本。设置为 5.0.0(12) 可确保应用在 API 12 及以上版本的设备上正常安装和运行，终端设备系统的 API 版本不能低于此配置值。
- `targetSdkVersion`：应用运行的目标 SDK 版本。对于系统侧 API 版本隔离的变更，应用在终端设备上运行时会呈现目标版本对应的行为。根据[官网推荐](https://developer.huawei.com/consumer/cn/doc/harmonyos-releases/overview-allversion)设置为 6.0.0(20)
- `compileSdkVersion`：编译应用工程所使用的 SDK 版本，需要满足compileSdkVersion≥targetSdkVersion，否则会出现报错提示。