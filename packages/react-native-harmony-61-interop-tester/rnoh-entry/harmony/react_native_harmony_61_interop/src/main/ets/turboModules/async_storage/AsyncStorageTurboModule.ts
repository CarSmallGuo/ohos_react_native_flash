/*
 * Copyright (c) 2024 Huawei Device Co., Ltd. All rights reserved
 * Use of this source code is governed by a MIT license that can be
 * found in the LICENSE file.
 */
/**
 * NOTICE: This file is copied from @react-native-oh-tpl/async-storage and adapted.
 *
 * AsyncStorage was initially part of React Native, which is why this copyright header is used.
 * It was later extracted and moved to a separate library.
 * @react-native-oh-tpl/async-storage is based on @react-native-async-storage/async-storage and has been slightly adapted for OHOS.
 */

import relationalStore from '@ohos.data.relationalStore';
import { UITurboModule, UITurboModuleContext } from '@rnoh/react-native-openharmony/ts';
import ReactDatabaseSupplier from './ReactDatabaseSupplier';
import AsyncLocalStorageUtil from './AsyncLocalStorageUtil';

class DatabaseMutex {
  private currentOperation: Promise<any> | null = null;

  async acquire<T>(operation: () => Promise<T>): Promise<T> {
    if (this.currentOperation) {
      await this.currentOperation;
    }
    this.currentOperation = operation();
    try {
      return await this.currentOperation;
    } finally {
      this.currentOperation = null;
    }
  }
}

const ERRORS = {
  INVALID_KEY: "Invalid key",
  INVALID_VALUE: "Invalid Value",
  DATABASE_ERROR: "Database Error"
} as const;

const createError = (message: string, key: string | null = null) => {
  const error: Record<string, string> = { message };
  if (key !== null) {
    error.key = key;
  }
  return error;
};

const MAX_SQL_KEYS = 999;

export const NAME = 'RNAsyncStorage'

export class AsyncStorageTurboModule extends UITurboModule {
  static readonly NAME: string = NAME
  private table = new ReactDatabaseSupplier()
  private mutex = new DatabaseMutex()

  constructor(ctx: UITurboModuleContext) {
    super(ctx);
    this.table.initialRdbStore(this.ctx.uiAbilityContext);
  }

  multiGet(keys: string[], callback: (error?: Object, result?: [string, string][] | null) => void) {
    this.runMultiGet(keys).then((result) => {
      callback(result[0], result[1])
    }).catch((e: Error) => {
      this.ctx.logger.debug(`AsyncStorage multiGet failed: ${e.message}`);
    })
  }

  async runMultiGet(keys: string[]): Promise<[Object, [string, string][] | null]> {
    return await this.mutex.acquire(() => this.asyncMultiGet(keys));
  }

  async asyncMultiGet(keys: string[]): Promise<[Object, [string, string][] | null]> {
    if (keys === null) {
      return [createError(ERRORS.INVALID_KEY), null];
    }
    if (!await this.table.ensureDatabase(this.ctx.uiAbilityContext)) {
      return [createError(ERRORS.DATABASE_ERROR), null];
    }

    const columns = [ReactDatabaseSupplier.KEY_COLUMN, ReactDatabaseSupplier.VALUE_COLUMN];
    const data: [string, string][] = [];

    for (let keyStart = 0; keyStart < keys.length; keyStart += MAX_SQL_KEYS) {
      const keyCount = Math.min(keys.length - keyStart, MAX_SQL_KEYS);
      const predicates = new relationalStore.RdbPredicates(ReactDatabaseSupplier.TABLE_CATALYST);
      predicates.in("KEY", AsyncLocalStorageUtil.buildKeySelection(keys, keyStart, keyCount));

      const cursor = await this.table.rdbStore.query(predicates, columns);
      try {
        const foundKeys = new Set<string>();

        if (cursor.goToFirstRow()) {
          do {
            const key = cursor.getString(cursor.getColumnIndex('KEY'));
            const value = cursor.getString(cursor.getColumnIndex('VALUE'));
            data.push([key, value]);
            foundKeys.add(key);
          } while (cursor.goToNextRow());
        }

        for (let i = keyStart; i < keyStart + keyCount; i++) {
          if (!foundKeys.has(keys[i])) {
            data.push([keys[i], '']);
          }
        }
      } catch (e) {
        this.ctx.logger.warn(`AsyncStorage multiGet query error: ${e.message}`);
        return [createError(e.message), null];
      } finally {
        cursor.close();
      }
    }

    return [null, data];
  }

  multiSet(keyValueArray: [string, string][], callback: (error?: Object) => void) {
    this.runMultiSet(keyValueArray).then((error) => {
      callback(error)
    }).catch((e: Error) => {
      this.ctx.logger.debug(`AsyncStorage multiSet failed: ${e.message}`);
    })
  }

  async runMultiSet(keyValueArray: [string, string][]): Promise<Object> {
    return await this.mutex.acquire(() => this.asyncMultiSet(keyValueArray));
  }

  async asyncMultiSet(keyValueArray: [string, string][]): Promise<Object> {
    if (keyValueArray.length === 0) {
      return null;
    }
    if (!await this.table.ensureDatabase(this.ctx.uiAbilityContext)) {
      return createError(ERRORS.DATABASE_ERROR);
    }

    try {
      this.table.rdbStore.beginTransaction();

      for (const [key, value] of keyValueArray) {
        if (key === null || value === null) {
            this.table.rdbStore.rollBack();
          return createError(ERRORS.INVALID_KEY);
        }

        const obj: relationalStore.ValuesBucket = { key, value };
        await this.table.rdbStore.insert(ReactDatabaseSupplier.TABLE_CATALYST, obj,
          relationalStore.ConflictResolution.ON_CONFLICT_REPLACE);
      }

      this.table.rdbStore.commit();
      return null;
    } catch (e) {
            this.table.rdbStore.rollBack();
      this.ctx.logger.warn(`AsyncStorage insert error: ${e.message}`);
      return createError(e.message);
    }
  }

  multiRemove(keys: string[], callback: (error?: Object) => void) {
    this.runMultiRemove(keys).then((error) => {
      callback(error)
    }).catch((e: Error) => {
      this.ctx.logger.debug(`AsyncStorage multiRemove failed: ${e.message}`);
    })
  }

  async runMultiRemove(keys: string[]): Promise<Object> {
    return await this.mutex.acquire(() => this.asyncMultiRemove(keys));
  }

  async asyncMultiRemove(keys: string[]): Promise<Object> {
    if (keys.length === 0) {
      return null;
    }
    if (!await this.table.ensureDatabase(this.ctx.uiAbilityContext)) {
      return createError(ERRORS.DATABASE_ERROR);
    }

    try {
      this.table.rdbStore.beginTransaction();

      for (let keyStart = 0; keyStart < keys.length; keyStart += MAX_SQL_KEYS) {
        const keyCount = Math.min(keys.length - keyStart, MAX_SQL_KEYS);
        const predicates = new relationalStore.RdbPredicates(ReactDatabaseSupplier.TABLE_CATALYST);
        predicates.in("KEY", AsyncLocalStorageUtil.buildKeySelection(keys, keyStart, keyCount));
        await this.table.rdbStore.delete(predicates);
      }

      this.table.rdbStore.commit();
      return null;
    } catch (e) {
            this.table.rdbStore.rollBack();
      this.ctx.logger.warn(`AsyncStorage multiRemove error: ${e.message}`);
      return createError(e.message);
    }
  }

  multiMerge(keyValueArray: [string, string][], callback: (error?: Object) => void) {
    this.runMultiMerge(keyValueArray).then((error) => {
      callback(error)
    }).catch((e: Error) => {
      this.ctx.logger.debug(`AsyncStorage multiMerge failed: ${e.message}`);
    })
  }

  async runMultiMerge(keyValueArray: [string, string][]): Promise<Object> {
    return await this.mutex.acquire(() => this.asyncMultiMerge(keyValueArray));
  }

  async asyncMultiMerge(keyValueArray: [string, string][]): Promise<Object> {
    if (!await this.table.ensureDatabase(this.ctx.uiAbilityContext)) {
      return createError(ERRORS.DATABASE_ERROR);
    }

    try {
      for (const [key, value] of keyValueArray) {
        if (key === null || value === null) {
          return createError(ERRORS.INVALID_KEY);
        }

        if (!await AsyncLocalStorageUtil.mergeImpl(this.table.rdbStore, key, value)) {
          return createError(ERRORS.DATABASE_ERROR);
        }
      }

      return null;
    } catch (e) {
      this.ctx.logger.warn(`AsyncStorage multiMerge error: ${e.message}`);
      return createError(e.message);
    }
  }

  clear(callback: (error?: Object) => void) {
    this.runClear().then((error) => {
      callback(error)
    }).catch((e: Error) => {
      this.ctx.logger.debug(`AsyncStorage clear failed: ${e.message}`);
    })
  }

  async runClear(): Promise<Object> {
    return await this.mutex.acquire(() => this.asyncClear());
  }

  async asyncClear(): Promise<Object> {
    if (!await this.table.ensureDatabase(this.ctx.uiAbilityContext)) {
      return createError(ERRORS.DATABASE_ERROR);
    }
    try {
      await this.table.deleteRdbStore(this.ctx.uiAbilityContext);
    } catch (e) {
      this.ctx.logger.warn(`AsyncStorage clear error: ${e.message}`);
      return createError(e.message)
    }
    return null;
  }

  getAllKeys(callback: (error?: Object, result?: string[] | null) => void) {
    this.runGetAllKeys().then((result) => {
      callback(result[0], result[1])
    }).catch((e: Error) => {
      this.ctx.logger.debug(`AsyncStorage getAllKeys failed: ${e.message}`);
    })
  }

  async runGetAllKeys(): Promise<[Object, string[] | null]> {
    return await this.mutex.acquire(() => this.asyncGetAllKeys());
  }

  async asyncGetAllKeys(): Promise<[Object, string[] | null]> {
    if (!await this.table.ensureDatabase(this.ctx.uiAbilityContext)) {
      return [createError(ERRORS.DATABASE_ERROR), null];
    }

    const data: string[] = [];
    const predicates = new relationalStore.RdbPredicates(ReactDatabaseSupplier.TABLE_CATALYST);
    predicates.isNotNull(ReactDatabaseSupplier.KEY_COLUMN);

    const cursor = await this.table.rdbStore.query(predicates);
    try {
      if (cursor.goToFirstRow()) {
        do {
          data.push(cursor.getString(cursor.getColumnIndex('KEY')));
        } while (cursor.goToNextRow());
      }
    } catch (e) {
      this.ctx.logger.warn(`AsyncStorage getAllKeys error: ${e.message}`);
      return [createError(e.message), null];
    } finally {
      cursor.close();
    }

    return [null, data];
  }
}


