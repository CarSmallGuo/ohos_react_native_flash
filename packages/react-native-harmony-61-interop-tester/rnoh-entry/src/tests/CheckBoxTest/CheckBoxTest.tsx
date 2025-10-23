/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
import { TestSuite } from '@rnoh/testerino';
import { OnChangeTest } from './OnChangeTest';

export function CheckBox() {
  return (
    <TestSuite name='CheckBox'>
      <OnChangeTest  />
    </TestSuite>
  );
}
