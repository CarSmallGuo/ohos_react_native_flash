import React, { useState } from 'react';
import {
  View,
  Text,
  TextInput,
  TouchableOpacity,
  StyleSheet,
  Alert,
  FlatList,
} from 'react-native';

const TextInputComplexTest = () => {
  const [text, setText] = useState('');
  const [email, setEmail] = useState('');
  const [password, setPassword] = useState('');
  const [passwordVisible, setPasswordVisible] = useState(false);
  const [results, setResults] = useState([]);
  const [username, setUsername] = useState('');

  const maxLength = 50;

  const validateEmail = (email) => {
    const emailRegex = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;
    return emailRegex.test(email);
  };

  const handleSearch = (query) => {
    if (query.length > 0) {
      setResults(
        Array.from({ length: 10 }, (_, i) => `${query} Result ${i + 1}`)
      );
    } else {
      setResults([]);
    }
  };

  const handleSubmit = () => {
    if (!username || !password) {
      Alert.alert('Error', 'Please fill in all fields.');
      return;
    }
    Alert.alert('Success', `Welcome, ${username}!`);
  };

  return (
    <View style={styles.container}>
      {/* Character Count */}
      <View style={styles.inputGroup}>
        <Text style={styles.label}>Enter Text (Max {maxLength} chars):</Text>
        <TextInput
          style={styles.input}
          value={text}
          onChangeText={(value) => setText(value)}
          maxLength={maxLength}
          placeholder="Type here..."
        />
        <Text style={styles.counter}>
          {text.length} / {maxLength}
        </Text>
      </View>

      {/* Email Validation */}
      <View style={styles.inputGroup}>
        <Text style={styles.label}>Email:</Text>
        <TextInput
          style={styles.input}
          value={email}
          onChangeText={(value) => setEmail(value)}
          keyboardType="email-address"
          placeholder="Enter your email"
        />
        {!validateEmail(email) && email.length > 0 && (
          <Text style={styles.error}>Invalid email address</Text>
        )}
      </View>

      {/* Password Input with Visibility Toggle */}
      <View style={styles.inputGroup}>
        <Text style={styles.label}>Password:</Text>
        <View style={styles.passwordContainer}>
          <TextInput
            style={[styles.input, { flex: 1 }]}
            value={password}
            onChangeText={(value) => setPassword(value)}
            secureTextEntry={!passwordVisible}
            placeholder="Enter your password"
          />
          <TouchableOpacity
            onPress={() => setPasswordVisible(!passwordVisible)}
            style={styles.toggleButton}
          >
            <Text style={styles.toggleButtonText}>
              {passwordVisible ? 'Hide' : 'Show'}
            </Text>
          </TouchableOpacity>
        </View>
      </View>

      {/* Real-time Search */}
      <View style={styles.inputGroup}>
        <Text style={styles.label}>Search:</Text>
        <TextInput
          style={styles.input}
          onChangeText={(value) => handleSearch(value)}
          placeholder="Search here..."
        />
        <FlatList
          data={results}
          keyExtractor={(item, index) => index.toString()}
          renderItem={({ item }) => <Text style={styles.result}>{item}</Text>}
          style={styles.searchResults}
        />
      </View>

      {/* Login Form */}
      <View style={styles.inputGroup}>
        <Text style={styles.label}>Login:</Text>
        <TextInput
          style={styles.input}
          value={username}
          onChangeText={(value) => setUsername(value)}
          placeholder="Username"
        />
        <TextInput
          style={styles.input}
          value={password}
          onChangeText={(value) => setPassword(value)}
          secureTextEntry
          placeholder="Password"
        />
        <TouchableOpacity style={styles.submitButton} onPress={handleSubmit}>
          <Text style={styles.submitButtonText}>Submit</Text>
        </TouchableOpacity>
      </View>
    </View>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    padding: 20,
    backgroundColor: '#f9f9f9',
  },
  inputGroup: {
    marginBottom: 20,
  },
  label: {
    fontSize: 16,
    marginBottom: 5,
    color: '#333',
  },
  input: {
    borderWidth: 1,
    borderColor: '#ddd',
    borderRadius: 5,
    padding: 10,
    fontSize: 16,
    backgroundColor: '#fff',
  },
  counter: {
    marginTop: 5,
    textAlign: 'right',
    fontSize: 14,
    color: '#666',
  },
  error: {
    color: 'red',
    fontSize: 14,
    marginTop: 5,
  },
  passwordContainer: {
    flexDirection: 'row',
    alignItems: 'center',
  },
  toggleButton: {
    marginLeft: 10,
  },
  toggleButtonText: {
    color: '#007AFF',
    fontSize: 16,
  },
  searchResults: {
    marginTop: 10,
  },
  result: {
    fontSize: 16,
    padding: 5,
    backgroundColor: '#eee',
    borderRadius: 5,
    marginBottom: 5,
  },
  submitButton: {
    marginTop: 10,
    backgroundColor: '#007AFF',
    paddingVertical: 10,
    alignItems: 'center',
    borderRadius: 5,
  },
  submitButtonText: {
    color: '#fff',
    fontSize: 16,
    fontWeight: 'bold',
  },
});

export default TextInputComplexTest;
