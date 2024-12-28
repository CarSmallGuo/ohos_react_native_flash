import React, { useState, useEffect } from 'react';
import {
  View,
  Text,
  TextInput,
  StyleSheet,
  ScrollView,
  TouchableOpacity,
  Animated,
  Alert,
  KeyboardAvoidingView,
  Platform,
} from 'react-native';
import AsyncStorage from '@react-native-async-storage/async-storage';

const textInputFields = [
  { label: 'Name', field: 'name', contentType: 'name', required: true },
  { label: 'Username', field: 'username', contentType: 'username', required: true },
  { label: 'Email Address', field: 'emailAddress', contentType: 'emailAddress', keyboardType: 'email-address', required: true },
  { label: 'Password', field: 'password', contentType: 'password', secureTextEntry: true, required: true },
  { label: 'New Password', field: 'newPassword', contentType: 'newPassword', secureTextEntry: true, required: true },
  { label: 'Telephone Number', field: 'telephoneNumber', contentType: 'telephoneNumber', keyboardType: 'phone-pad', required: false },
  { label: 'Postal Code', field: 'postalCode', contentType: 'postalCode', keyboardType: 'default', required: true },
  { label: 'City', field: 'city', contentType: 'addressCity', keyboardType: 'default', required: true },
  { label: 'State', field: 'state', contentType: 'addressState', keyboardType: 'default', required: true },
  { label: 'Street Address', field: 'streetAddress', contentType: 'streetAddressLine1', keyboardType: 'default', required: false },
  { label: 'Credit Card Number', field: 'creditCardNumber', contentType: 'creditCardNumber', keyboardType: 'numeric', required: false },
];

const App = () => {
  const [inputs, setInputs] = useState({});
  const [errors, setErrors] = useState({});
  const [animatedOpacity] = useState(new Animated.Value(0));
  const [pageIndex, setPageIndex] = useState(0);
  const fieldsPerPage = 4;

  useEffect(() => {
    const loadSavedData = async () => {
      try {
        const savedData = await AsyncStorage.getItem('@form_data');
        if (savedData) {
          setInputs(JSON.parse(savedData));
        }
      } catch (error) {
        console.error('Failed to load saved data:', error);
      }
    };

    loadSavedData();
  }, []);

  const handleInputChange = (field, value) => {
    setInputs((prev) => ({ ...prev, [field]: value }));

    // Example of dynamic field updates: Auto-fill city and state based on postal code
    if (field === 'postalCode') {
      if (value === '12345') {
        setInputs((prev) => ({
          ...prev,
          city: 'Springfield',
          state: 'IL',
        }));
      }
    }

    if (errors[field]) {
      setErrors((prev) => ({ ...prev, [field]: null }));
    }
  };

  const validateField = (field, value) => {
    if (!value && textInputFields.find((f) => f.field === field)?.required) {
      return `${field} is required.`;
    }

    if (field === 'emailAddress') {
      const emailRegex = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;
      if (!emailRegex.test(value)) {
        return 'Invalid email address.';
      }
    }

    if (field === 'telephoneNumber') {
      const phoneRegex = /^[0-9]{10,15}$/;
      if (value && !phoneRegex.test(value)) {
        return 'Invalid telephone number.';
      }
    }

    if (field === 'postalCode') {
      const postalRegex = /^[A-Za-z0-9]{3,10}$/;
      if (!postalRegex.test(value)) {
        return 'Invalid postal code.';
      }
    }

    if (field === 'creditCardNumber') {
      const creditCardRegex = /^[0-9]{13,19}$/;
      if (value && !creditCardRegex.test(value)) {
        return 'Invalid credit card number.';
      }
    }

    return null;
  };

  const validatePage = () => {
    let isValid = true;
    const newErrors = {};
    const currentFields = textInputFields.slice(
      pageIndex * fieldsPerPage,
      (pageIndex + 1) * fieldsPerPage
    );

    currentFields.forEach(({ field }) => {
      const error = validateField(field, inputs[field]);
      if (error) {
        isValid = false;
        newErrors[field] = error;
      }
    });

    setErrors(newErrors);
    return isValid;
  };

  const handleNextPage = () => {
    if (validatePage()) {
      setPageIndex((prev) => prev + 1);
    } else {
      Animated.sequence([
        Animated.timing(animatedOpacity, { toValue: 1, duration: 500, useNativeDriver: true }),
        Animated.timing(animatedOpacity, { toValue: 0, duration: 1000, useNativeDriver: true }),
      ]).start();
    }
  };

  const handleSubmit = async () => {
    if (!validatePage()) {
      return;
    }

    try {
      await AsyncStorage.setItem('@form_data', JSON.stringify(inputs));
      Alert.alert('Success', 'Form submitted and saved locally.');
      setInputs({});
    } catch (error) {
      Alert.alert('Error', 'Failed to save data.');
    }
  };

  const renderFields = () => {
    const currentFields = textInputFields.slice(
      pageIndex * fieldsPerPage,
      (pageIndex + 1) * fieldsPerPage
    );

    return currentFields.map(({ label, field, contentType, secureTextEntry, keyboardType, required }, index) => (
      <View key={index} style={styles.inputGroup}>
        <Text style={styles.label}>
          {label} {required && <Text style={styles.required}>*</Text>}:
        </Text>
        <TextInput
          style={[
            styles.input,
            errors[field] && { borderColor: 'red', backgroundColor: '#ffe6e6' },
          ]}
          value={inputs[field] || ''}
          onChangeText={(value) => handleInputChange(field, value)}
          textContentType={contentType}
          secureTextEntry={secureTextEntry}
          keyboardType={keyboardType}
          placeholder={`Enter ${label.toLowerCase()}`}
        />
        {errors[field] && <Text style={styles.errorText}>{errors[field]}</Text>}
      </View>
    ));
  };

  return (
    <KeyboardAvoidingView
      style={styles.container}
      behavior={Platform.OS === 'ios' ? 'padding' : undefined}
    >
      <Animated.Text style={[styles.errorBanner, { opacity: animatedOpacity }]}>
        Please fix the errors in the form.
      </Animated.Text>
      <ScrollView contentContainerStyle={styles.formContainer}>
        {renderFields()}
        <View style={styles.buttonGroup}>
          {pageIndex > 0 && (
            <TouchableOpacity style={styles.button} onPress={() => setPageIndex((prev) => prev - 1)}>
              <Text style={styles.buttonText}>Back</Text>
            </TouchableOpacity>
          )}
          {pageIndex < Math.ceil(textInputFields.length / fieldsPerPage) - 1 ? (
            <TouchableOpacity style={styles.button} onPress={handleNextPage}>
              <Text style={styles.buttonText}>Next</Text>
            </TouchableOpacity>
          ) : (
            <TouchableOpacity style={styles.button} onPress={handleSubmit}>
              <Text style={styles.buttonText}>Submit</Text>
            </TouchableOpacity>
          )}
        </View>
      </ScrollView>
    </KeyboardAvoidingView>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: '#f9f9f9',
  },
  formContainer: {
    padding: 20,
  },
  inputGroup: {
    marginBottom: 20,
  },
  label: {
    fontSize: 16,
    marginBottom: 5,
    color: '#333',
  },
  required: {
    color: 'red',
  },
  input: {
    borderWidth: 1,
    borderColor: '#ddd',
    borderRadius: 5,
    padding: 10,
    fontSize: 16,
    backgroundColor: '#fff',
  },
  errorText: {
    color: 'red',
    fontSize: 14,
    marginTop: 5,
  },
  errorBanner: {
    textAlign: 'center',
    marginBottom: 10,
    color: 'white',
    backgroundColor: 'red',
    padding: 10,
    borderRadius: 5,
  },
  buttonGroup: {
    flexDirection: 'row',
    justifyContent: 'space-between',
  },
  button: {
    backgroundColor: '#007AFF',
    paddingVertical: 15,
    paddingHorizontal: 30,
    borderRadius: 5,
  },
  buttonText: {
    color: '#fff',
    fontSize: 16,
    fontWeight: 'bold',
  },
});

export default App;
