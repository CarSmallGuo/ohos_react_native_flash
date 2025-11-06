/**
 * NOTICE: This file is copied from @react-native-oh-tpl/async-storage and adapted.
 *
 * AsyncStorage was initially part of React Native, which is why this copyright header is used.
 * It was later extracted and moved to a separate library.
 * @react-native-oh-tpl/async-storage is based on @react-native-async-storage/async-storage and has been slightly adapted for OHOS.
 */

import relationalStore from '@ohos.data.relationalStore';
import ReactDatabaseSupplier from './ReactDatabaseSupplier'

export default class AsyncLocalStorageUtil {
  static buildKeySelection(keys: string[], keyStart: number, keyCount: number): string[] {
    return keys.slice(keyStart, keyStart + keyCount);
  }

  static async getItemImpl(db: relationalStore.RdbStore, key: string): Promise<string | null> {
    const columns = [ReactDatabaseSupplier.VALUE_COLUMN];
    const predicates = new relationalStore.RdbPredicates(ReactDatabaseSupplier.TABLE_CATALYST);
    predicates.equalTo(ReactDatabaseSupplier.KEY_COLUMN, key);

    const cursor = await db.query(predicates, columns);
    try {
      if (!cursor.goToFirstRow()) {
        return null;
      }
      return cursor.getString(cursor.getColumnIndex('VALUE'));
    } catch (e) {
      return null;
    } finally {
      cursor.close();
    }
  }

  static async setItemImpl(db: relationalStore.RdbStore, key: string, value: string): Promise<boolean> {
    const obj: relationalStore.ValuesBucket = { key, value };
    try {
      db.beginTransaction();
      const inserted = await db.insert(ReactDatabaseSupplier.TABLE_CATALYST, obj,
        relationalStore.ConflictResolution.ON_CONFLICT_REPLACE);
      db.commit();
      return inserted !== -1;
    } catch (e) {
      return false;
    }
  }

  static async mergeImpl(db: relationalStore.RdbStore, key: string, value: string): Promise<boolean> {
    try {
      const oldValue = await this.getItemImpl(db, key);
      let newValue: string;

      if (oldValue == null) {
        newValue = value;
      } else {
        const oldJSON: Record<string, any> = JSON.parse(oldValue);
        const newJSON: Record<string, any> = JSON.parse(value);
        this.deepMergeInto(oldJSON, newJSON);
        newValue = JSON.stringify(oldJSON);
      }

      return await this.setItemImpl(db, key, newValue);
    } catch (e) {
      return false;
    }
  }

  private static deepMergeInto(oldJSON: Record<string, any>, newJSON: Record<string, any>): void {
    for (const key of Object.keys(newJSON)) {
      const newValue = JSON.stringify(newJSON[key]);
      const oldValue = JSON.stringify(oldJSON[key]);

      const newJSONObject = this.optJSONObject(newValue);
      const oldJSONObject = this.optJSONObject(oldValue);

      if (newJSONObject !== null && oldJSONObject !== null) {
        this.deepMergeInto(oldJSONObject, newJSONObject);
        oldJSON[key] = oldJSONObject;
      } else {
        oldJSON[key] = newJSON[key];
      }
    }
  }

  private static optJSONObject(value: string): Record<string, any> | null {
    try {
      const jsonObject = JSON.parse(value);
      if (typeof jsonObject === "object" && jsonObject && !Array.isArray(jsonObject)) {
        return jsonObject;
      }
    } catch (e) {
      return null;
    }
    return null;
  }
}


