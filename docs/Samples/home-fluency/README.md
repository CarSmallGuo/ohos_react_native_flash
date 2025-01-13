
# 介绍

本示例展示了RN如何实现一个高性能的瀑布流首页。

# 工程目录
```
home-fluency
├── AwesomeProject 前端工程
├── HomeFluency 鸿蒙工程
├── react-native-harmony RN鸿蒙化包
├── react-native-harmony-cli RN鸿蒙化手脚架
└── README.md
```

# 安装教程
1. 将 `rnoh-react-native-harmony-xx.tgz` 放到 `react-native-harmony` 文件夹下，然后修改 `AwesomeProject/package.json` 的 `react-native-harmony` 依赖路径；
2. 将 `rnoh-react-native-harmony-cli-xx.tgz` 放到 `react-native-harmony-cli` 文件夹下；
3. 将 `react_native_openharmony-xxx.har` 放到 `HomeFluency/libs` 文件夹下，并修改 `HomeFluency/oh-package.json5` 和 `HomeFluency/entry/oh-package.json5` 的依赖路径；
4. 用 DevEco Studio 打开 `HomeFluency`，执行 **Sync and Refresh Project**；
5. 在 `AwesomeProject` 中运行 **npm i** 安装依赖，运行 **npm run dev** 生成bundle文件，运行 **npm start** 启动metro服务；
6. 回到 DevEco Studio，点击右上角的 **run** 启动项目；
7. 如果启动的是metro服务，还需要运行 `hdc rport tcp:8081 tcp:8081` 来转发8081端口，然后再在手机上重新打开应用。
