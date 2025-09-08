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


