/**
 * NOTICE: This file is copied from @react-native-oh-tpl/async-storage and adapted.
 *
 * AsyncStorage was initially part of React Native, which is why this copyright header is used.
 * It was later extracted and moved to a separate library.
 * @react-native-oh-tpl/async-storage is based on @react-native-async-storage/async-storage and has been slightly adapted for OHOS.
 */

import relationalStore from '@ohos.data.relationalStore';

export default class CommonConstants {
  static readonly STORE_CONFIG: relationalStore.StoreConfig = {
    name: 'RKStorage.db',
    securityLevel: relationalStore.SecurityLevel.S1
  };
  static readonly TAG = '[RNOH] AsyncStorage';
}


