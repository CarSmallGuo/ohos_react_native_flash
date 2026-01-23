# Expo vs React Native 前端代码差异与迁移指南

## 一、Expo vs React Native 代码差异分析

### 1. 项目初始化和配置

**Expo:**
```javascript
// app.json 或 app.config.js
{
  "expo": {
    "name": "MyApp",
    "slug": "my-app",
    "plugins": ["expo-camera"]
  }
}
```

**React Native:**
```javascript
// 需要手动配置 android/app/build.gradle, ios/Podfile 等原生文件
// metro.config.js, babel.config.js 等配置
```

### 2. 导入原生模块的方式

**Expo:**
```javascript
import { Camera } from 'expo-camera';
import * as Location from 'expo-location';
import * as ImagePicker from 'expo-image-picker';
import { StatusBar } from 'expo-status-bar';
import Constants from 'expo-constants';
```

**React Native:**
```javascript
import { Camera } from 'react-native-camera';
import Geolocation from '@react-native-community/geolocation';
import { launchImageLibrary } from 'react-native-image-picker';
import { StatusBar } from 'react-native';
// 没有 Constants，需要用其他方式获取设备信息
import DeviceInfo from 'react-native-device-info';
```

### 3. 权限处理

**Expo:**
```javascript
import * as Permissions from 'expo-permissions';
// 或使用各模块自带的权限方法
const { status } = await Camera.requestCameraPermissionsAsync();
```

**React Native:**
```javascript
import { PermissionsAndroid, Platform } from 'react-native';
// 或使用 react-native-permissions
import { request, PERMISSIONS } from 'react-native-permissions';

const permission = Platform.select({
  android: PERMISSIONS.ANDROID.CAMERA,
  ios: PERMISSIONS.IOS.CAMERA,
});
const result = await request(permission);
```

### 4. 导航

**Expo (通常使用 expo-router):**
```javascript
// app/_layout.tsx
import { Stack } from 'expo-router';

export default function Layout() {
  return <Stack />;
}

// 页面跳转
import { router } from 'expo-router';
router.push('/details');
```

**React Native (通常使用 @react-navigation):**
```javascript
import { NavigationContainer } from '@react-navigation/native';
import { createStackNavigator } from '@react-navigation/stack';

const Stack = createStackNavigator();

function App() {
  return (
    <NavigationContainer>
      <Stack.Navigator>
        <Stack.Screen name="Home" component={HomeScreen} />
      </Stack.Navigator>
    </NavigationContainer>
  );
}

// 页面跳转
navigation.navigate('Details');
```

### 5. 字体加载

**Expo:**
```javascript
import { useFonts } from 'expo-font';

const [fontsLoaded] = useFonts({
  'CustomFont': require('./assets/fonts/CustomFont.ttf'),
});
```

**React Native:**
```javascript
// 需要在 react-native.config.js 中配置
module.exports = {
  assets: ['./assets/fonts'],
};
// 然后运行 npx react-native-asset
```

### 6. 环境变量

**Expo:**
```javascript
// 使用 expo-constants 或 .env 文件
import Constants from 'expo-constants';
const apiUrl = Constants.expoConfig.extra.apiUrl;
```

**React Native:**
```javascript
// 使用 react-native-config
import Config from 'react-native-config';
const apiUrl = Config.API_URL;
```

---

## 二、迁移步骤

### 第一步：创建新的 React Native 项目
```bash
npx react-native init MyApp
# 或使用模板
npx react-native init MyApp --template react-native-template-typescript
```

### 第二步：迁移依赖包

| Expo 包 | React Native 替代方案 |
|---------|----------------------|
| `expo-camera` | `react-native-camera` / `react-native-vision-camera` |
| `expo-location` | `@react-native-community/geolocation` |
| `expo-image-picker` | `react-native-image-picker` |
| `expo-file-system` | `react-native-fs` |
| `expo-secure-store` | `react-native-keychain` |
| `expo-notifications` | `@react-native-firebase/messaging` |
| `expo-linear-gradient` | `react-native-linear-gradient` |
| `expo-router` | `@react-navigation/native` |
| `expo-splash-screen` | `react-native-splash-screen` |
| `expo-status-bar` | 使用 RN 内置 `StatusBar` |

### 第三步：修改导入语句

批量替换导入语句，例如：
```javascript
// 替换前
import { StatusBar } from 'expo-status-bar';

// 替换后
import { StatusBar } from 'react-native';
```

### 第四步：处理原生链接

```bash
# iOS
cd ios && pod install && cd ..

# Android 通常自动链接
```

### 第五步：调整 API 调用方式

很多 Expo 模块的 API 与 RN 社区模块略有不同，需要逐一调整。

---

## 三、常见注意事项

1. **Expo 特有功能**：如 `expo-updates`、`expo-dev-client` 在纯 RN 中需要其他方案替代

2. **开发体验差异**：Expo 的热重载和调试工具更集成，RN 需要单独配置

3. **原生代码**：纯 RN 可以直接修改 `android/` 和 `ios/` 目录下的原生代码

4. **构建发布**：Expo 使用 EAS Build，RN 需要配置 Fastlane 或手动构建

---

## 四、语法层面的细微差别

在语法层面，Expo 和 React Native 的前端代码**几乎没有差别**，因为 Expo 本质上是基于 React Native 的封装。两者都使用：

- 相同的 JSX 语法
- 相同的 React Hooks
- 相同的核心组件 (`View`, `Text`, `Image`, `ScrollView` 等)
- 相同的样式系统 (`StyleSheet`)

### 1. 导入来源不同

```javascript
// 两者完全相同
import { View, Text, TouchableOpacity, StyleSheet } from 'react-native';
```

唯一不同的是**第三方模块**的导入：

```javascript
// Expo
import { LinearGradient } from 'expo-linear-gradient';

// React Native
import LinearGradient from 'react-native-linear-gradient';
```

### 2. 入口文件

**Expo:**
```javascript
// App.js - 直接导出组件
export default function App() {
  return <View />;
}
```

**React Native:**
```javascript
// index.js - 需要注册应用
import { AppRegistry } from 'react-native';
import App from './App';
import { name as appName } from './app.json';

AppRegistry.registerComponent(appName, () => App);
```

### 3. 某些模块 API 的细微差异

```javascript
// Expo - ImagePicker
import * as ImagePicker from 'expo-image-picker';
const result = await ImagePicker.launchImageLibraryAsync({
  mediaTypes: ImagePicker.MediaTypeOptions.Images,
});
const uri = result.assets[0].uri;

// React Native - react-native-image-picker
import { launchImageLibrary } from 'react-native-image-picker';
const result = await launchImageLibrary({ mediaType: 'photo' });
const uri = result.assets[0].uri;
```

### 4. 平台特定代码（完全相同）

```javascript
// 两者都支持
import { Platform } from 'react-native';

const styles = StyleSheet.create({
  container: {
    paddingTop: Platform.OS === 'ios' ? 44 : 0,
    ...Platform.select({
      ios: { shadowColor: 'black' },
      android: { elevation: 4 },
    }),
  },
});
```

---

## 五、总结

| 方面 | 是否有差异 |
|------|-----------|
| JSX 语法 | ❌ 无差异 |
| React Hooks | ❌ 无差异 |
| 核心组件 | ❌ 无差异 |
| StyleSheet | ❌ 无差异 |
| 第三方模块导入 | ✅ 包名不同 |
| 第三方模块 API | ✅ 调用方式略有不同 |
| 入口文件 | ✅ 注册方式不同 |

**结论**：如果你的 Expo 代码只使用了 `react-native` 核心组件，迁移时**代码完全不需要修改**。只有使用了 `expo-*` 开头的包时，才需要替换为对应的 React Native 社区包并调整 API 调用。
