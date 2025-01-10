# 同步代码

```sh
git clone https://gitee.com/openharmony-sig/ohos_react_native

# 更新子仓库代码
git submodule update --init

# 更新boost子仓库代码
pushd tester/harmony/react_native_openharmony/src/main/cpp/third-party/boost
git submodule update --init
popd
```

# 打包源码har包

> 下载`鸿蒙@Next`的[Command Line Tools](https://developer.huawei.com/consumer/cn/download/command-line-tools-for-hmos)，解压后路径设置为`OHOS_CMD`变量

```sh
$ cd tester/harmony

# Windows为 %OHOS_CMD%，macOS/Linux为 $OHOS_CMD
$ $OHOS_CMD/bin/ohpm install --all
$ $OHOS_CMD/bin/hvigorw assembleHar -m module -p module=react_native_openharmony@default

# 产物路径
# react_native_openharmony/build/default/outputs/default/react_native_openharmony.har
```

# 打包预编译har包

TODO