import {createContext} from 'react';
import {TestCaseResultType} from '../core';

export type TestCaseType = 'automated' | 'manual' | 'example' | 'logical';
export type Filter = (testCaseCtx: {
  testCaseType: TestCaseType;
  tags: string[];
}) => boolean;

interface TestingContextType {
  registerTestCase: (testCaseId: string) => void;
  reportTestCaseResult: (
    testCaseId: string,
    result: TestCaseResultType,
  ) => void;
  onTestSuiteComplete: () => void;
  isSequential: boolean | {pauseOnFailure: boolean};
  filter: Filter;
}

export const TestingContext = createContext<undefined | TestingContextType>(
  undefined,
);

interface TestSuiteContextType {
  testSuiteName: string;
  testSuiteId: string;
  depth: number;
  onTestCaseIgnored: (testCaseId: string) => void;
}

export const TestSuiteContext = createContext<undefined | TestSuiteContextType>(
  undefined,
);

interface TestCaseContextType {
  reportTestCaseResult: (result: TestCaseResultType) => void;
}

export const TestCaseContext = createContext<TestCaseContextType | undefined>(
  undefined,
);
