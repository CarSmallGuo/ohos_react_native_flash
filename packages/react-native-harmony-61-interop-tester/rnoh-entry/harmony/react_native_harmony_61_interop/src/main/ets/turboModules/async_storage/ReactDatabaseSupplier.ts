/**
 * NOTICE: This file is copied from @react-native-oh-tpl/async-storage and adapted.
 *
 * AsyncStorage was initially part of React Native, which is why this copyright header is used.
 * It was later extracted and moved to a separate library.
 * @react-native-oh-tpl/async-storage is based on @react-native-async-storage/async-storage and has been slightly adapted for OHOS.
 */

import common from '@ohos.app.ability.common'
import relationalStore from '@ohos.data.relationalStore'

export default class ReactDatabaseSupplier {
  static DATABASE_NAME = "RKStorage.db"
  static TABLE_CATALYST = "catalystLocalStorage"
  static KEY_COLUMN = "key"
  static VALUE_COLUMN = "value"

  private DATABASE_VERSION = 1
  private SLEEP_TIME_MS = 50
  private VERSION_TABLE_CREATE =
    `CREATE TABLE IF NOT EXISTS ${ReactDatabaseSupplier.TABLE_CATALYST} (${ReactDatabaseSupplier.KEY_COLUMN} TEXT PRIMARY KEY, ${ReactDatabaseSupplier.VALUE_COLUMN} TEXT NOT NULL)`

  rdbStore: relationalStore.RdbStore = null

  async initialRdbStore(context: common.UIAbilityContext) {
    try {
      if (this.rdbStore !== null) {
        return
      }
      const storeConfig = {
        name: ReactDatabaseSupplier.DATABASE_NAME,
        securityLevel: relationalStore.SecurityLevel.S1
      }
      this.rdbStore = await relationalStore.getRdbStore(context, storeConfig)
      this.rdbStore.version = this.DATABASE_VERSION
      await this.rdbStore.executeSql(this.VERSION_TABLE_CREATE)
    } catch (err) {
      throw new Error(`Initial RdbStore failed: ${err.message}`)
    }
  }

  async deleteRdbStore(context: common.UIAbilityContext) {
    try {
      if (this.rdbStore === null) {
        throw new Error('The rdbStore does not exist.')
      }
      await relationalStore.deleteRdbStore(context, ReactDatabaseSupplier.DATABASE_NAME)
      this.rdbStore = null
    } catch (err) {
      throw new Error(`Delete RdbStore failed: ${err.message}`)
    }
  }

  async ensureDatabase(context: common.UIAbilityContext): Promise<boolean> {
    if (this.rdbStore !== null) {
      return true
    }

    for (let tries = 0; tries < 3; tries++) {
      try {
        await this.initialRdbStore(context)
        if (this.rdbStore !== null) {
          await this.sleep(this.SLEEP_TIME_MS)
          return true
        }
      } catch (e) {
        if (tries === 2) {
          throw new Error(`Ensure database failed: ${e.message}`)
        }
      }
    }

    throw new Error('Ensure database failed: Unable to initialize after 3 attempts')
  }

  private sleep(delay: number): Promise<void> {
    return new Promise(resolve => setTimeout(resolve, delay))
  }
}


