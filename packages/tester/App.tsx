import React, { useEffect, useRef } from 'react';
import { View, ScrollView, StyleSheet, Animated } from 'react-native';

const BOX_COUNT = 1500;
const BOX_SIZE = 50;
const BOXES_PER_ROW = 5;

function App() {
  const rowCount = Math.ceil(BOX_COUNT / BOXES_PER_ROW);
  const translateX = useRef(new Animated.Value(0)).current;
  const boxWidth = useRef(new Animated.Value(60)).current;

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

    // 布局动画：width 60 -> 300 -> 60，会触发周围组件重新布局
    Animated.loop(
      Animated.sequence([
        Animated.timing(boxWidth, {
          toValue: 300,
          duration: 1500,
          useNativeDriver: false, // 布局属性不支持 nativeDriver
        }),
        Animated.timing(boxWidth, {
          toValue: 60,
          duration: 1500,
          useNativeDriver: false,
        }),
      ])
    ).start();
  }, [translateX, boxWidth]);

  return (
    <View style={styles.wrapper}>
      {/* 布局动画：width 变化会触发周围组件重新布局 */}
      <View style={styles.layoutAnimRow}>
        <Animated.View
          style={[
            styles.layoutAnimBox,
            { width: boxWidth },
          ]}
        />
        <View style={styles.layoutAnimNeighbor}>
          <Animated.View style={styles.layoutAnimLabel} />
        </View>
      </View>

      {/* 最上方的 JS 动画 View（transform，不触发重布局） */}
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
  layoutAnimRow: {
    flexDirection: 'row',
    alignItems: 'center',
    padding: 10,
    backgroundColor: '#f0f0f0',
  },
  layoutAnimBox: {
    height: 50,
    backgroundColor: 'green',
    borderRadius: 8,
  },
  layoutAnimNeighbor: {
    flex: 1,
    height: 50,
    backgroundColor: 'orange',
    borderRadius: 8,
    marginLeft: 10,
    justifyContent: 'center',
    alignItems: 'center',
  },
  layoutAnimLabel: {
    width: 30,
    height: 30,
    backgroundColor: 'white',
    borderRadius: 15,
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
