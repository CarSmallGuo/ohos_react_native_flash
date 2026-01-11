import React, { useState, useEffect } from 'react';
import { View, StyleSheet, Dimensions } from 'react-native';

const { width, height } = Dimensions.get('window');

/**
 * 测试绝对定位 - DirectNodeManager 的设计目标场景
 * 使用 position: 'absolute' 手动指定位置
 */
function TestAbsolute() {
  const [boxCount, setBoxCount] = useState(1500);
  const [boxSize, setBoxSize] = useState(100);

  // 5秒后减少1个组件，同时增大尺寸
  useEffect(() => {
    const timer = setTimeout(() => {
      setBoxCount(1499);
      setBoxSize(120);
    }, 5000);
    return () => clearTimeout(timer);
  }, []);

  // 生成方块
  const boxes = [];
  const spacing = 20; // 方块之间的间距

  for (let i = 0; i < boxCount; i++) {
    const top = 10 + i * (boxSize + spacing);

    boxes.push(
      <View
        key={i}
        style={[
          styles.box,
          {
            top: top,
            width: boxSize,
            height: boxSize,
            backgroundColor: 'red',
          }
        ]}
      />
    );
  }

  return (
    <View style={styles.container}>
      {boxes}
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: '#1a1a2e', // 深色背景
  },
  // 通用方块样式
  box: {
    position: 'absolute',
    left: 10,
  },
});

export default TestAbsolute;
