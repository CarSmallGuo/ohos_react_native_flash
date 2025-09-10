/**
 * NOTICE: This file is copied from @react-native-oh-tpl/async-storage and adapted.
 *
 * AsyncStorage was initially part of React Native, which is why this copyright header is used.
 * It was later extracted and moved to a separate library.
 * @react-native-oh-tpl/async-storage is based on @react-native-async-storage/async-storage and has been slightly adapted for OHOS.
 */

export default class AsyncLocker {
  ModifyRunning: Promise<Object> | null
  MultiGetRunning: Promise<[Object, [string, string][] | null]> | null
  GetAllKeysRunning: Promise<[Object, string[] | null]> | null

  constructor() {
    this.ModifyRunning = null;
    this.MultiGetRunning = null;
    this.GetAllKeysRunning = null;
  }
}


