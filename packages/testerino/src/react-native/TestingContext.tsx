/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import {createContext} from 'react';
import {TestCaseResultType} from '../core';

export type TestCaseType = 'automated' | 'manual' | 'example' | 'logical';
export type Filter = (testCaseCtx: {
  testCaseType: TestCaseType;
  tags: string[];
}) => boolean;

export const TestingContext = createContext<
  | undefined
  | {
      registerTestCase: (testCaseId: string) => void;
      reportTestCaseResult: (
        testCaseId: string,
        result: TestCaseResultType,
      ) => void;
      onTestSuiteComplete: () => void;
      isSequential: boolean | {pauseOnFailure: boolean};
      filter: Filter;
    }
>(undefined);

export const TestSuiteContext = createContext<
  | undefined
  | {
      testSuiteName: string;
      testSuiteId: string;
      depth: number;
      onTestCaseIgnored: (testCaseId: string) => void;
    }
>(undefined);

export const TestCaseContext = createContext<
  undefined | {reportTestCaseResult: (result: TestCaseResultType) => void}
>(undefined);
