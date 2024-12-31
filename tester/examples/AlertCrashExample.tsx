import React from 'react';
import { View, Button, Alert, StyleSheet } from 'react-native';

const AlerCrashExample = () => {
  const showAlert = () => {
    Alert.alert(
      "Alert", 
      "This is a Alert Dialog", 
      [
        {
          text: "FistButton", 
          onPress: () => console.log("Click first button"),
          style: "cancel", 
        },
        {
          text: "SecondButton", 
          onPress: () => console.log("Click second button"),
        },
      ],
      { cancelable: true } 
    );
  };

  return (
    <View style={styles.container}>
      <Button title="showAlert" onPress={showAlert} />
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