/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
import React from 'react';
import {View, Platform, StatusBar} from 'react-native';
import {OfficialRNTester} from './src/OfficialRNTester';

function App() {
  return (
    <View
      style={{
        flex: 1,
        paddingTop: Platform.OS === 'harmony' ? StatusBar.currentHeight : 0,
      }}>
      <OfficialRNTester />
    </View>
  );
}

export default App;
