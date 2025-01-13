import React, { useState, useEffect } from 'react';
import { Modal, Text, StyleSheet, Animated, View } from 'react-native';

interface CustomToastProps {
  message: string;
  visible: boolean
}
const CustomToast = (props: CustomToastProps) => {
  return (
    <Modal
      visible={props.visible}
      transparent={true}
      animationType='fade'
    >
      <View style={styles.container}>
        <Animated.View style={[styles.toast]}>
          <Text style={styles.message}>{props.message}</Text>
        </Animated.View>
      </View>
    </Modal>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    justifyContent: 'flex-end',
    alignItems: 'center',
    backgroundColor: 'rgba(0, 0, 0, 0)',
    paddingBottom: 108,
    shadowColor: '#000', // 阴影颜色
    shadowOffset: { width: 0, height: 4 }, // 阴影偏移量
    shadowOpacity: 0.1, // 阴影透明度
    shadowRadius: 6, // 阴影模糊半径
    elevation: 3, // Android特有属性，用于实现阴影效果
  },
  toast: {
    backgroundColor: 'rgba(255, 255, 255, 1)',
    width: 244,
    height: 35,
    display: 'flex',
    justifyContent: 'center',
    alignItems: 'center',
    borderRadius: 18,
    paddingHorizontal: 16,
    paddingVertical: 8,
  },
  message: {
    color: 'rgba(0, 0, 0, 0.8)',
    fontSize: 14,
  },
});
// ... (styles remain the same)

export default CustomToast;