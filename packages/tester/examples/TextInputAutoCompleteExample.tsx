import React, {useState} from 'react';
import {View, TextInput, StyleSheet, Text, Button} from 'react-native';

export const TextInputAutoCompleteExample = () => {
  const [name, setName] = useState('');
  const [streetAddress, setStreetAddress] = useState('');

  return (
    <View style={styles.container}>
      <Text style={styles.label}>Name:</Text>
      <TextInput
        style={styles.input}
        onChangeText={setName}
        value={name}
        autoComplete="name"
        placeholder="Enter your name"
        textContentType="name"
      />

      <Text style={styles.label}>Street Address:</Text>
      <TextInput
        style={styles.input}
        onChangeText={setStreetAddress}
        value={streetAddress}
        autoComplete="street-address"
        placeholder="Enter your street address"
        textContentType="addressCityAndState"
      />

      <Button title="Submit" onPress={() => console.log('Submit pressed')} />
    </View>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    justifyContent: 'center',
    padding: 20,
  },
  label: {
    marginBottom: 10,
    color: 'white',
  },
  input: {
    marginBottom: 20,
    height: 40,
    borderColor: 'gray',
    borderWidth: 1,
    paddingHorizontal: 10,
    backgroundColor: 'white',
  },
});
