# React Native 鸿蒙化版本信息
当前React Native鸿蒙版本基于社区RN 0.72.5进行适配，发布版本信息如下：
| 名称                          | 版本号                            |
| ----------------------------- | -------------------------------|
| react-native-harmony.tgz        | 0.72.59 |
| react-native-harmony-cli.tgz    | 0.0.28 |
| react_native_openharmony-5.1.0.205.har                          | 0.72.59 |
| react_native_openharmony_release-5.1.0.205.har                  | 5.1.0.205 |

配套IDE、SDK版本和手机ROM：
| 名称                          | 版本号                            |
| ----------------------------- | -------------------------------|
| DevEco Studio     | DevEco Studio 5.1.0.249 |
| HarmonyOS SDK     | HarmonyOS SDK 5.1.0.52(SP3) |
| 手机ROM           | ALN-AL00 205.1.0.52(SP31DEVC00E52R4P1) <br> ALN-AL80 205.1.0.52(SP31DEVC00E52R4P1) <br> BRA-AL00 205.1.0.52(SP31DEVC00E52R4P1) |

## 新增特性

### 支持Worker线程执行自定义任务

RNOH 5.0.0.715及以上版本，支持Worker线程执行自定义任务。在`EtsUITurboModuleContext`和`RNComponentContext`中添加`runOnWorkerThread`方法，允许`UITurboModules`和`ArkTS`组件调度WorkerTurboModule线程上的任务。

### RN适配支持新增11种智能填充类型

RNOH 5.1.0.205及以上版本，智能填充作为鸿蒙竞争力能力，解决用户输入数据的便捷性问题，使用自定义的枚举类型，与ArkUI侧提供的枚举类型数值对应。

RN适配支持新增11种智能填充类型：
| username                  | 输入场景                  |
| ------------------------- | ------------------------ |
| passportNumber | 护照号 |
| validity | 护照签发地 |
| flightNumber | 航班号 |
| licenseNumber | 驾驶证号 |
| licenceFileNumber | 驾驶证档案编号 |
| licencePlateNumber | 车牌号 |
| engineNumber | 行驶证发动机号 |
| vehicleldNumber | 车辆识别号 |
| organization | 发票拾头名称 |
| taxld | 税号 |