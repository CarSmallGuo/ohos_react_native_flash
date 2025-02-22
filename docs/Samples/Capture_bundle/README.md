# 说明

这是一个支持捕捉bundle包的内部异常的示例工程。

# 目录结构

ReactProject -- RN 侧工程  
NativeProject -- 原生工程

# 环境搭建

1. 在 `ReactProject` 目录下执行 **npm i @react-native-oh/react-native-harmony@x.x.x**或**yarn add @react-native-oh/react-native-harmony@x.x.x** 安装依赖，执行 **npm run dev** 生成 bundle；
2. 在 `entry` 目录下执行 **ohpm i @rnoh/react-native-openharmony@x.x.x** 安装依赖；
3. 检查 `NativeProject`、`entry` 目录下是否生成 `oh-modules` 文件夹；
4. 用 DevEco Studio 打开 `NativeProject`，执行 **Sync and Refresh Project**；
5. 点击右上角的 **run** 启动项目。

# 预览
运行界面  
![捕捉bundle异常运行界面图](../../zh-cn/figures/捕捉bundle运行界面图.png)

日志输出
- 基础错误信息   
- 错误消息   
- 错误建议   
- 额外数据  
- 堆栈数据  
- RNInstanceError类型的错误实例    

![异常bundle日志信息输出图](../../zh-cn//figures/异常bundle错误信息输出.png)