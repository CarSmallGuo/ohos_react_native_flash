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