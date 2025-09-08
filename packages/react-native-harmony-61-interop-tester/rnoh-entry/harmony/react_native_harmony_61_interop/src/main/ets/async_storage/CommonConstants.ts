import relationalStore from '@ohos.data.relationalStore';

export default class CommonConstants {
  static readonly STORE_CONFIG: relationalStore.StoreConfig = {
    name: 'RKStorage.db',
    securityLevel: relationalStore.SecurityLevel.S1
  };
  static readonly TAG = '[RNOH] AsyncStorage';
}


