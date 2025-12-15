const {useState} = require('react');
const {View, TextInput, StyleSheet, Text, Button} = require('react-native');

const TextInputAutoCompleteTypeExample = () => {
  const [password, setPassword] = useState('');
  const [streetAddress, setStreetAddress] = useState('');

  return (
    <View style={styles.container}>
      <Text style={styles.description}>
        To test autoCompleteType prop, please setup password autofill on your
        device. Firstly, go to to Password Vault, setup password and enable
        autofill for it. Then, run the following example, and touch the text
        input field. You should see a suggestion to autofill the password.
      </Text>
      <TextInput
        style={styles.input}
        onChangeText={setPassword}
        value={password}
        autoCompleteType="new-password"
        placeholder="Enter your password"
        textContentType="newPassword"
      />

      {/* Do not remove textinput below, autofill for password works only if at least two provided */}
      <Text style={styles.label}>Street Address:</Text>
      <TextInput
        style={styles.input}
        onChangeText={setStreetAddress}
        value={streetAddress}
        placeholder="Enter your street address"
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

exports.displayName = 'TextInputAutoCompleteTypeExample';
exports.title = '[RNOH] <TextInputAutoCompleteTypeExample>';
exports.description =
  'A simple example of TextInput with autoCompleteType prop for a password field.';
exports.examples = [
  {
    title: 'TextInput with AutoCompleteType',
    description:
      'This example demonstrates the use of autoCompleteType prop in TextInput for password autofill.',
    render: function () {
      return <TextInputAutoCompleteTypeExample />;
    },
  },
];
