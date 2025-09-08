const { useState } = require('react');
const { View, TextInput, StyleSheet, Text, Button } = require('react-native');

export const TextInputAutoCompleteExample = () => {
  const [password, setPassword] = useState('');

  return (
    <View style={styles.container}>
      <Text style={styles.description}>
        To test autoCompleteType prop, please setup password autofill on your device.
        Firstly, go to to Password Vault, setup password and enable autofill for it.
        Then, run the following example, and touch the text input field. You should see
        a suggestion to autofill the password.
      </Text>
      <Text style={styles.label}>Password:</Text>
      <TextInput
        style={styles.input}
        onChangeText={setPassword}
        value={password}
        autoCompleteType="password-new" 
        placeholder="Enter your password"
        secureTextEntry={true}
        textContentType="password"
      />
      <Button title="Submit" onPress={() => console.log("Password submitted")} />
    </View>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    justifyContent: 'center',
    padding: 20,
  },
  description: {
    marginBottom: 20,
    fontSize: 16,
    color: '#666',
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