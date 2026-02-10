import React from 'react';
import { View, ScrollView, StyleSheet } from 'react-native';

const BOX_COUNT = 1500;
const BOX_SIZE = 50;
const BOXES_PER_ROW = 5;

function App() {
  const rowCount = Math.ceil(BOX_COUNT / BOXES_PER_ROW);

  return (
    <ScrollView style={styles.container} contentContainerStyle={styles.contentContainer}>
      {Array.from({ length: rowCount }, (_, rowIndex) => (
        <View key={rowIndex} style={styles.row}>
          {Array.from({ length: BOXES_PER_ROW }, (_, colIndex) => {
            const boxIndex = rowIndex * BOXES_PER_ROW + colIndex;
            if (boxIndex >= BOX_COUNT) return null;
            return <View key={boxIndex} style={styles.box} />;
          })}
        </View>
      ))}
    </ScrollView>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: 'white',
  },
  contentContainer: {
    padding: 5,
  },
  row: {
    flexDirection: 'row',
    borderWidth: 1,
    borderColor: '#ccc',
    marginBottom: 5,
    padding: 5,
  },
  box: {
    width: BOX_SIZE,
    height: BOX_SIZE,
    margin: 2.5,
    backgroundColor: 'red',
  },
});

export default App;
