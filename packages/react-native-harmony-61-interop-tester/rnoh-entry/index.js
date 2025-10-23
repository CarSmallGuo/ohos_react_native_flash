/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
*
* This source code is licensed under the MIT license found in the
* LICENSE file in the root directory of this source tree.
*/
//@ts-check

/**
 * Import index.js from legacy-rn61-project directly, if your application needs to be identical on all platforms.
 */
// import "../legacy-rn61-project/index"

import { AppRegistry, TouchableOpacity, View, Text } from 'react-native';
import { name as appName } from '../legacy-rn61-project/app.json';
//@ts-ignore
import RNTesterApp from '../legacy-rn61-project/RNTester/RNTesterApp.harmony';
import RNOHTesterApp from '../rnoh-entry/src/App';
import { useState } from 'react';

AppRegistry.registerComponent(appName, () => OfficialAndCustomTesterWrapper);

function OfficialAndCustomTesterWrapper() {
  const [activeTesterName, setActiveTesterName] = useState('RNTester');

  return (
    <View style={{ flex: 1, position: 'relative' }}>
      <TouchableOpacity
        onPress={() => {
          setActiveTesterName((current) =>
            current === 'RNTester' ? 'RNOHTester' : 'RNTester'
          );
        }}
        style={{
          width: 72,
          backgroundColor: 'rgba(128,128,128,0.75)',
          justifyContent: 'center',
          padding: 8,
          paddingLeft: 16,
          position: 'absolute',
          top: 156,
          right: 0,
          zIndex: 100,
          borderTopLeftRadius: 256,
          borderBottomLeftRadius: 256,
        }}
      >
        <Text style={{ fontSize: 8, color: "white" }}>
          Go to {activeTesterName === 'RNTester' ? 'RNOHTester' : 'RNTester'}
        </Text>
      </TouchableOpacity>
      {activeTesterName === 'RNTester' ? <RNTesterApp /> : <RNOHTesterApp />}
    </View>
  );
}
