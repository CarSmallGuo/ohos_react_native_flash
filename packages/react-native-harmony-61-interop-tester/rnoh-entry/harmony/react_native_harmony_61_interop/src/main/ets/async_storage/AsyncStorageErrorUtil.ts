/**
 * NOTICE: This file is copied from @react-native-oh-tpl/async-storage and adapted.
 *
 * AsyncStorage was initially part of React Native, which is why this copyright header is used.
 * It was later extracted and moved to a separate library.
 * @react-native-oh-tpl/async-storage is based on @react-native-async-storage/async-storage and has been slightly adapted for OHOS.
 */

export default class AsyncStorageErrorUtil {
  static getError(key: string | null, errorMessage: string) {
    let errorMap: Record<string, string> = {};
    errorMap["message"] = errorMessage;
    if (key !== null) {
      errorMap["key"] = key;
    }
    return errorMap;
  }

  static getInvalidKeyError(key: string | null): Record<string, string> {
    return AsyncStorageErrorUtil.getError(key, "Invalid key");
  }

  static getInvalidValueError(key: string | null): Record<string, string> {
    return AsyncStorageErrorUtil.getError(key, "Invalid Value");
  }

  static getDBError(key: string | null): Record<string, string> {
    return AsyncStorageErrorUtil.getError(key, "Database Error");
  }
}


