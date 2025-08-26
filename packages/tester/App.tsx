import React from 'react';
import {
  SafeAreaView,
  ScrollView,
  StatusBar,
  StyleSheet,
  View,
} from 'react-native';
import * as exampleByName from './examples';
import {NavigationContainer, Page} from './components';
import {Benchmarker, DeepTree, SierpinskiTriangle} from './benchmarks';
import {PortalHost, PortalProvider} from '@gorhom/portal';
import * as testSuiteByName from './tests';
import {Tester} from '@rnoh/testerino';
import {Environment} from './contexts';
import {TextInput, Text} from 'react-native';

const {TesterExample, SequentialTester, ...remainingExampleByName} =
  exampleByName;

function App() {
  return (
    <Environment>
      <View style={{flex: 1, backgroundColor: 'white'}}>
        <StatusBar barStyle="light-content" />
        <SafeAreaView
          style={{flex: 1, justifyContent: 'center', alignItems: 'center'}}>
          <TextInput
            style={{
              height: 40,
              width: 200,
              borderColor: 'gray',
              borderWidth: 1,
              color: 'red',
              textAlign: 'center', // centers text inside the input
            }}
            placeholder="sss"
            placeholderTextColor="red">
            fragment 0  
            <Text style={{color: 'green'}}> fragment 1 </Text>
            <Text style={{color: 'blue'}}> fragment 2 </Text>
          </TextInput>
        </SafeAreaView>
      </View>
    </Environment>
  );
}

export default App;
