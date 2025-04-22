import React from 'react';
import {StyleSheet, View, Text} from 'react-native';
import * as exampleByName from './examples';

const {TesterExample, SequentialTester, ...remainingExampleByName} =
  exampleByName;

function App() {
  console.log(StyleSheet.hairlineWidth);
  return (
    <View
      style={{
        marginTop: 128,
      }}>
      <Text style={styles.test}>Hello</Text>
    </View>
  );
}

const styles = StyleSheet.create({
  test: {
    borderBottomWidth: StyleSheet.hairlineWidth,
    // borderBottomWidth: 5,
  },
});

export default App;
