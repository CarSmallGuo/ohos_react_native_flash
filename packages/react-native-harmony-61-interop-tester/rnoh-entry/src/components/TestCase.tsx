/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
import { LogicalTestCase, TestCase as _TestCase } from '@rnoh/testerino';
import { SmartManualTestCaseProps } from '@rnoh/testerino/src/react-native/ManualTestCase';
import { SmartAutomatedTestCaseProps } from '@rnoh/testerino/src/react-native/AutomatedTestCase';
import React from 'react';

export const TestCase = {
  Example: Example,
  Manual: Manual,
  Logical: Logical,
  Automated: Automated,
};

type SupportedTags = 'dev' | 'sequential';

type TesterSkipProp = boolean | string;

export function Example({
  itShould,
  children,
  skip,
  tags,
  modal,
}: {
  itShould: string;
  children: any;
  modal?: boolean;
  skip?: TesterSkipProp;
  tags?: SupportedTags[];
}) {
  return (
    <_TestCase itShould={itShould} modal={modal} tags={tags} skip={skip}>
      {children}
    </_TestCase>
  );
}

export function Manual<TState = undefined>({
  itShould,
  skip,
  tags,
  modal,
  initialState,
  arrange,
  assert,
}: {
  itShould: string;
  skip?: TesterSkipProp;
  tags?: SupportedTags[];
  modal?: boolean;
  initialState: TState;
  arrange: SmartManualTestCaseProps<TState>['arrange'];
  assert: SmartManualTestCaseProps<TState>['assert'];
}) {
  return (
    <_TestCase
      itShould={itShould}
      modal={modal}
      tags={tags}
      skip={skip}
      initialState={initialState}
      arrange={arrange}
      assert={assert}
    />
  );
}

export function Logical({
  itShould,
  skip,
  tags,
  fn,
}: {
  itShould: string;
  skip?: TesterSkipProp;
  tags?: SupportedTags[];
  fn: React.ComponentProps<typeof LogicalTestCase>['fn'];
}) {
  return <_TestCase itShould={itShould} skip={skip} tags={tags} fn={fn} />;
}

export function Automated<TState = undefined>({
  itShould,
  skip,
  tags,
  modal,
  initialState,
  arrange,
  act,
  assert,
}: {
  itShould: string;
  skip?: TesterSkipProp;
  tags?: SupportedTags[];
  modal?: boolean;
  initialState: TState;
  arrange: SmartAutomatedTestCaseProps<TState>['arrange'];
  act: SmartAutomatedTestCaseProps<TState>['act'];
  assert: SmartAutomatedTestCaseProps<TState>['assert'];
}) {
  return (
    <_TestCase
      itShould={itShould}
      modal={modal}
      tags={tags}
      skip={skip}
      initialState={initialState}
      arrange={arrange}
      act={act}
      assert={assert}
    />
  );
}
