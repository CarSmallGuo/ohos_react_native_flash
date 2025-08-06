/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
import React, {useState} from 'react';
import RNTesterExampleList from './official-rn-tester/components/RNTesterExampleList';
import {ComponentExamples} from './official-rn-tester/utils/RNTesterList';
import RNTesterExampleContainer from './official-rn-tester/components/RNTesterExampleContainer';
import {Button, View} from 'react-native';

export function OfficialRNTester() {
  const [activeExampleName, setActiveExampleName] = useState();

  if (activeExampleName !== undefined) {
    const activeExample = ComponentExamples.find((example) => {
      return example.key === activeExampleName;
    });

    if (activeExample) {
      return (
        <View style={{flex: 1}}>
          <Button
            onPress={() => {
              setActiveExampleName(undefined);
            }}
            title="Go Back"
          />
          <RNTesterExampleContainer module={activeExample.module} />
        </View>
      );
    }
  }

  return (
    <RNTesterExampleList
      list={{APIExamples: [], ComponentExamples, Modules: []}}
      displayTitleRow={true}
      disableSearch={true}
      onNavigate={(data) => {
        switch (data.type) {
          case 'RNTesterExampleAction':
            setActiveExampleName(data.openExample);
            break;
          default:
            console.warn('Unsupported Action: ', data.type);
        }
      }}
    />
  );
}
