/**
 * MIT License
 *
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This code is licensed under the MIT License.
 * Please see the LICENSE-MIT file for more information.
 */
import React, { useEffect, useRef } from 'react';
import { StyleSheet, View, TextInput, Button, ScrollView } from 'react-native';

const InputDemo = () => {
  const scrollRef = useRef<ScrollView | null>(null);

  const scroll = () => {
    scrollRef.current?.scrollToEnd({ animated: false });
  }

  useEffect(() => {
    // setTimeout(() => {
    scroll()
    // }, 1000);
  }, []);

  return (
    <View style={styles.container}>
    <Button title={"Click"} onPress={() => {
    scroll()
  }} />
  <Button title={"Click"} onPress={() => {
  scroll()
}} />
  <Button title={"Click"} onPress={() => {
  scroll()
}} />
  <ScrollView style={styles.flexItem} ref={(ref) => (scrollRef.current = ref)}>
  <TextInput style={styles.input} placeholder="请输入AAA" />
  <TextInput style={styles.input} placeholder="请输入BBB" />
  <TextInput style={styles.input} placeholder="请输入CCC" />
  <TextInput style={styles.input} placeholder="请输入DDD" />
  <TextInput style={styles.input} placeholder="请输入EEE" />
  <TextInput style={styles.input} placeholder="请输入FFF" />
  <TextInput style={styles.input} placeholder="请输入GGG" />
  <TextInput style={styles.input} placeholder="请输入HHH" />
  <TextInput style={styles.input} placeholder="请输入III" />
  <TextInput style={styles.input} placeholder="请输入JJJ" />
  <TextInput style={styles.input} placeholder="请输入KKK" />
  <TextInput style={styles.input} placeholder="请输入LLL" />
  </ScrollView>
  </View>
);
};

export default InputDemo;

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: 'white',
  },
  flexItem: {
    flex: 1,
  },
  input: {
    margin: 20,
    borderWidth: 1,
    borderColor: 'black',
    borderRadius: 12,
    fontSize: 16,
    padding: 8,
  },
});
