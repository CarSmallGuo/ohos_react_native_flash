/**
 * @license MIT License
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 * 
 * This code is licensed under the MIT License.
 * Please see the LICENSE file for more information.
 */
import React from 'react';
import { ScrollView, View, Text, SafeAreaView } from 'react-native';

const MyScrollView = () => {
  const data = Array.from({ length: 100 }, (_, i) => `Item #${i + 1}`);
  return (
    <SafeAreaView>
      <ScrollView overScrollMode="auto">
        {data.map((item, index) => (
          <View key={index} style={{ padding: 10, borderBottomWidth: 1, borderBottomColor: '#ccc', backgroundColor: 'yellow' }}>
            <Text>{item}</Text>
          </View>
        ))}
      </ScrollView>
    </SafeAreaView>

  );
};

export default MyScrollView;