import React from 'react';
import { View, Button, Alert, StyleSheet } from 'react-native';

const AlerCrashExample = () => {
  const showAlert = () => {
    Alert.alert(
      "警告", 
      "这是一个示例警告框", 
      [
        {
          text: "取消", 
          onPress: () => console.log("点击了取消按钮"),
          style: "cancel", 
        },
        {
          text: "确定", 
          onPress: () => console.log("点击了确定按钮"),
        },
      ],
      { cancelable: true } 
    );
  };

  return (
    <View style={styles.container}>
      <Button title="显示警告框" onPress={showAlert} />
    </View>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
  },
});

export default AlerCrashExample;