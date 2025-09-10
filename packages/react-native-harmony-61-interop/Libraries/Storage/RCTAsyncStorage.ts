/**
 * NOTICE: This file is copied from @react-native-oh-tpl/async-storage and adapted.
 *
 * AsyncStorage was initially part of React Native, which is why this copyright header is used.
 * It was later extracted and moved to a separate library.
 * @react-native-oh-tpl/async-storage is based on @react-native-async-storage/async-storage and has been slightly adapted for OHOS.
 */

import { NativeModules, TurboModuleRegistry, Platform } from "react-native";
import { shouldFallbackToLegacyNativeModule } from "./shouldFallbackToLegacyNativeModule.ts";

// TurboModuleRegistry falls back to NativeModules so we don't have to try go
// assign NativeModules' counterparts if TurboModuleRegistry would resolve
// with undefined.
// @ts-ignore
let RCTAsyncStorage = TurboModuleRegistry ? Platform.OS === "harmony"
    ? TurboModuleRegistry.get("RNCAsyncStorage")
    : TurboModuleRegistry.get("PlatformLocalStorage") || // Support for external modules, like react-native-windows
      TurboModuleRegistry.get("RNC_AsyncSQLiteDBStorage") ||
      TurboModuleRegistry.get("RNCAsyncStorage")
  : NativeModules["PlatformLocalStorage"] || // Support for external modules, like react-native-windows
    NativeModules["RNC_AsyncSQLiteDBStorage"] ||
    NativeModules["RNCAsyncStorage"];

if (!RCTAsyncStorage && shouldFallbackToLegacyNativeModule()) {
  if (TurboModuleRegistry) {
    RCTAsyncStorage =
      TurboModuleRegistry.get("AsyncSQLiteDBStorage") ||
      TurboModuleRegistry.get("AsyncLocalStorage");
  } else {
    RCTAsyncStorage =
      NativeModules["AsyncSQLiteDBStorage"] ||
      NativeModules["AsyncLocalStorage"];
  }
}

export default RCTAsyncStorage;