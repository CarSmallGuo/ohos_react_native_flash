import React, {useState} from 'react';
import {Text, Button, ScrollView} from 'react-native';
import {SAMPLE_PARAGRAPH_TEXT} from '../tests/TextTest/fixtures';

export function TextWidthExample() {
  const [bool, setBool] = useState(true);

  return (
    <ScrollView
      style={{flex: 1, backgroundColor: 'white'}}
      contentContainerStyle={{padding: 20}}>
      <Text style={{width: bool ? 200 : 0}}>{SAMPLE_PARAGRAPH_TEXT}</Text>

      <Button
        onPress={() => {
          setBool(!bool);
        }}
        title="PRESS ME"
      />
    </ScrollView>
  );
}
