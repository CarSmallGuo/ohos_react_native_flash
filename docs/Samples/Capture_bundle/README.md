# 说明

这是一个RN支持捕捉bundle包的内部异常的工程。

# 目录结构

Capturing_Bundles_RNProject -- RN 侧工程  
Capturing_Bundles_NativeProject -- 原生工程

# 环境搭建

1. 在 `RNProject` 目录下执行 **npm i @react-native-oh/react-native-harmony@x.x.x** 安装依赖，执行 **npm run dev** 生成 bundle；
2. 在 `entry` 目录下执行 **ohpm i @rnoh/react-native-openharmony@x.x.x** 安装依赖；
3. 检查 `Capturing_Bundles_NativeProject`、`entry` 目录下是否生成 `oh-modules` 文件夹；
4. 用 DevEco Studio 打开 Capturing_Bundles_NativeProject，执行 **Sync and Refresh Project**；
5. 点击右上角的 **run** 启动项目。
