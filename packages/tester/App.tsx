import React, {useLayoutEffect} from 'react';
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
import {LogBox, Button} from 'react-native';
import {ContainerView} from 'react-native-sample-package';

const {TesterExample, SequentialTester, ...remainingExampleByName} =
  exampleByName;

function App() {
  return (
    <SafeAreaView>
      <ContainerView>
        <Button onPress={() => console.log(2222)} title={'IDK'} />
      </ContainerView>
    </SafeAreaView>
  );
}

export default App;
