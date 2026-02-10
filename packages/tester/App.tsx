import React, { useEffect, useRef } from 'react';
import { View, ScrollView, StyleSheet, Animated } from 'react-native';

const BOX_COUNT = 1500;
const BOX_SIZE = 50;
const BOXES_PER_ROW = 5;

function App() {
  const rowCount = Math.ceil(BOX_COUNT / BOXES_PER_ROW);
  const translateX = useRef(new Animated.Value(0)).current;

  useEffect(() => {
    // 创建往返移动动画：0 -> 200 -> 0
    Animated.loop(
      Animated.sequence([
        Animated.timing(translateX, {
          toValue: 200,
          duration: 1000,
          useNativeDriver: false, // DirectBinding 模式下需要使用 JS 驱动
        }),
        Animated.timing(translateX, {
          toValue: 0,
          duration: 1000,
          useNativeDriver: false,
        }),
      ])
    ).start();
  }, [translateX]);

  return (
    <View style={styles.wrapper}>
      {/* 最上方的 JS 动画 View */}
      <Animated.View
        style={[
          styles.animatedBox,
          {
            transform: [{ translateX }],
          },
        ]}
      />

      {/* 原有的 ScrollView */}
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
    </View>
  );
}

const styles = StyleSheet.create({
  wrapper: {
    flex: 1,
  },
  animatedBox: {
    width: 60,
    height: 60,
    backgroundColor: 'blue',
    borderRadius: 8,
    margin: 10,
  },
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
