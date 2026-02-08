import React from 'react';
import { View, StyleSheet, ScrollView } from 'react-native';

const BOX_COUNT = 1500;

function App() {
  return (

      <View style={styles.container}>
        {Array.from({ length: BOX_COUNT }, (_, i) => (
          <View key={i} style={styles.box} />
        ))}
      </View>

  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    flexDirection: 'row',
    flexWrap: 'wrap',
    padding: 5,
  },
  box: {
    width: 100,
    height: 100,
    margin: 2.5,
    backgroundColor: 'red',
  },
});

export default App;
