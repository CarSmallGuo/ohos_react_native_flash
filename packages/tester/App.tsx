import React from 'react';
import { View, StyleSheet, Dimensions, TouchableOpacity, Text } from 'react-native';

const { width: SCREEN_WIDTH, height: SCREEN_HEIGHT } = Dimensions.get('window');

const COLORS = [
  '#FF6B6B', '#4ECDC4', '#45B7D1', '#96CEB4', '#FFEAA7',
  '#DDA0DD', '#98D8C8', '#F7DC6F', '#BB8FCE', '#85C1E9',
  '#F1948A', '#82E0AA', '#F8C471', '#AED6F1', '#D2B4DE',
];

const randomBoxes = Array.from({ length: 30 }, (_, i) => ({
  id: i,
  left: Math.floor(Math.random() * (SCREEN_WIDTH - 80)),
  top: Math.floor(Math.random() * (SCREEN_HEIGHT - 80)),
  size: 30 + Math.floor(Math.random() * 60),
  color: COLORS[i % COLORS.length],
}));

function App() {
  return (
    <View style={styles.container} collapsable={false}>
      <TouchableOpacity style={styles.button} onPress={() => {}}>
        <Text style={styles.buttonText}>Button</Text>
      </TouchableOpacity>
      {randomBoxes.map((box) => (
        <View
          key={box.id}
          style={{
            position: 'absolute',
            left: box.left,
            top: box.top,
            width: box.size,
            height: box.size,
            backgroundColor: box.color,
            borderRadius: 4,
          }}
        />
      ))}
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: '#ffffff',
  },
  button: {
    backgroundColor: '#007AFF',
    paddingHorizontal: 20,
    paddingVertical: 10,
    borderRadius: 8,
    alignSelf: 'center',
    marginTop: 20,
  },
  buttonText: {
    color: '#ffffff',
    fontSize: 16,
    fontWeight: 'bold',
  },
});

export default App;
