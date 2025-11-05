/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
import React from 'react';
import {TestSuite} from '@rnoh/testerino';
import {TestCase} from '../../components';
// @ts-ignore
import {CheckBox} from 'react-native';
import {useEnvironment} from '../../contexts';

export function OnChangeTest() {
  const {
    env: {driver},
  } = useEnvironment();

  return (
    <TestSuite name="onChange">
      <TestCase.Automated
        itShould="receive onChange event after click"
        tags={['sequential']}
        initialState={{isChecked: false, ref: React.createRef<any>()}}
        arrange={({state, setState, done}) => {
          return (
            <CheckBox
              ref={state.ref}
              onChange={(e: any) => {
                const nativeEvent = e.nativeEvent;
                setState(current => ({
                  ...current,
                  isChecked: nativeEvent.value,
                }));
                setTimeout(done, 500);
              }}
              value={state.isChecked}
            />
          );
        }}
        act={({state: {ref}}) => {
          driver?.click({ref});
        }}
        assert={({expect, state}) => {
          expect(state.isChecked).to.be.true;
        }}
      />
    </TestSuite>
  );
}
