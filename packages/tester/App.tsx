import React from 'react';
import { View, Text, StyleSheet } from 'react-native';

function App() {
  return (
    <View style={styles.container} collapsable={false}>
      <View style={styles.redBox} />
      <Text style={styles.text}>Hello React Native</Text>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
    backgroundColor: '#ffffff',
  },
  redBox: {
    width: 200,
    height: 200,
    backgroundColor: 'red',
  },
  text: {
    marginTop: 20,
    fontSize: 16,
    color: '#000000',
  },
});

export default App;
