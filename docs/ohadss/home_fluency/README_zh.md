
# 介绍
本示例针对应用开发中相当常见的瀑布流页面场景，基于按需渲染、组件复用等技术，使用RN框架实现了高性能瀑布流页面。

## 效果预览
![](./RNHomeFluency/screenshots/home_fluency.gif)

（页面由顶部搜素框，功能区，瀑布流，瀑布流卡片由直播卡片、图片卡片、视频卡片组成）


**操作流程：**
1. 确保手机已成功接入网络；
2. 执行下拉刷新操作：触发网络请求，展示加载动画，数据加载完成后隐藏加载动画并刷新页面内容；
3. 执行上拉加载更多操作：触发网络请求，展示加载动画，数据加载完成后隐藏加载动画并展示更多卡片内容；
4. 在瀑布流中，如果存在完整直播卡片，直播卡片会自动开始播放；
5. 点击底部首页 Tab 时，页面自动滚动回到顶部。

## 场景实现
详细场景实现，请参考[基于RN框架实现高性能瀑布流页面](https://developer.huawei.com/consumer/cn/forum/topic/0202160237461682658)。

# 工程目录
```
home_fluency
├── RNHomeFluency 前端工程
└── HomeFluency 原生工程
```

# 安装教程
1. 替换 RNHomeFluency/package.json、HomeFluency/oh-package.json5 和 HomeFluency/entry/oh-package.json5 中的 @rnoh/react-native-openharmony 版本（可选：升级版本）。
2. 在 RNHomeFluency 中，运行 npm i --force 安装依赖，然后运行 npm run dev 生成打包文件，运行 npm start 启动 Metro 服务；
3. 在 DevEco Studio 中打开 HomeFluency，执行 同步并刷新项目，然后将 RNHomeFluency/HomeFluency/entry 复制并替换到 HomeFluency/entry；
4. 返回 DevEco Studio，点击右上角的 运行 按钮启动项目；
5. 如果 Metro 服务正在运行，还需要执行 hdc rport tcp:8081 tcp:8081 来转发 8081 端口，然后重新打开设备上的应用。