/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
import React from 'react';
import {
  SafeAreaView,
  ScrollView,
  StatusBar,
  StyleSheet,
  View,
} from 'react-native';
import { NavigationContainer, Page } from './components';
import * as testSuiteByName from './tests';
import { Filter, Tester } from '@rnoh/testerino';
import { Environment } from './contexts';

function App() {
  return (
    <Environment>
      <View style={{ backgroundColor: 'black' }}>
        <StatusBar barStyle='light-content' />
        <SafeAreaView style={{ paddingBottom: 0 }}>
          <NavigationContainer>
            <Page name='CONCURRENT TESTER'>
              <ConcurrentTester
                filter={({ tags }) => {
                  return !tags.includes('sequential');
                }}
              />
            </Page>
            <Page name='CONCURRENT TESTER: DEV'>
              <ConcurrentTester
                filter={({ tags }) => {
                  return !tags.includes('sequential') && tags.includes('dev');
                }}
              />
            </Page>
            <Page name={'SEQUENTIAL TESTER'}>
              <SequentialTester
                filter={({ tags }) => {
                  return tags.includes('sequential');
                }}
              />
            </Page>
            <Page name='SEQUENTIAL TESTER: DEV'>
              <SequentialTester
                filter={({ tags }) => {
                  return tags.includes('sequential') && tags.includes('dev');
                }}
              />
            </Page>
            <View
              style={[
                StyleSheet.absoluteFill,
                { zIndex: 100, pointerEvents: 'box-none' },
              ]}
            ></View>
          </NavigationContainer>
        </SafeAreaView>
      </View>
    </Environment>
  );
}

function ConcurrentTester({ filter }: { filter?: Filter }) {
  const scrollRef = React.useRef<ScrollView>(null);

  return (
    <View style={{ width: '100%', height: '100%', backgroundColor: '#222' }}>
      <Tester style={{ flex: 1 }} filter={filter}>
        <ScrollView
          style={{ width: '100%', backgroundColor: '#333' }}
          ref={scrollRef}
        >
          {Object.keys(testSuiteByName).map((testSuiteName) => {
            const TestSuite = testSuiteByName[testSuiteName as keyof typeof testSuiteByName];
            // these tests use SampleTurboModule which is not available in the tester
            return <TestSuite key={testSuiteName} />;
          })}
        </ScrollView>
      </Tester>
    </View>
  );
}

function SequentialTester({ filter }: { filter?: Filter }) {
  return (
    <View style={{ width: '100%', height: '100%', backgroundColor: '#222' }}>
      <Tester
        style={{ flexDirection: 'column', height: '100%' }}
        sequential={{ pauseOnFailure: true }}
        filter={filter}
      >
        {Object.keys(testSuiteByName).map((testSuiteName) => {
          const TestSuite = testSuiteByName[testSuiteName as keyof typeof testSuiteByName];
          return <TestSuite key={testSuiteName} />;
        })}
      </Tester>
    </View>
  );
}

export default App;
