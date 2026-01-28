import React from 'react';
import { View, Text, StyleSheet } from 'react-native';

function App() {
  return (
    <View style={styles.container} collapsable={false}>
      {[...Array(10)].map((_, i) => (
        <View key={i} style={styles.redBox} />
      ))}
      <Text style={styles.text}>Hello React Native</Text>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    flexDirection: 'row',
    flexWrap: 'wrap',
    justifyContent: 'center',
    alignContent: 'flex-start',
    backgroundColor: '#ffffff',
  },
  redBox: {
    width: 100,
    height: 100,
    backgroundColor: 'red',
    margin: 5,
  },
  text: {
    marginTop: 20,
    fontSize: 16,
    color: '#000000',
  },
});

export default App;
