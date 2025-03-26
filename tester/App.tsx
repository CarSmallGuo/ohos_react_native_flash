import React, {useRef} from 'react';
import {
  TextInput,
  View,
  TouchableOpacity,
  StyleSheet,
  Text,
} from 'react-native';
import {enableScreens} from 'react-native-screens';
enableScreens(false);

import {NavigationContainer} from '@react-navigation/native';
import {createStackNavigator} from '@react-navigation/stack';

const Stack = createStackNavigator();

function ScrollViewA({navigation}) {
  const onRight = () => {
    navigation.push('ScrollViewB', {});
  };
  return (
    <View style={[styles.view]}>
      <TouchableOpacity onPress={onRight}>
        <Text style={{backgroundColor: '#eee', height: 40, fontSize: 18}}>
          Jump to ScrollViewB
        </Text>
      </TouchableOpacity>
    </View>
  );
}

function ScrollViewB() {
  return (
    <View style={[styles.view]}>
      <TextInput style={styles.input} />
    </View>
  );
}

const App = () => {
  return (
    <NavigationContainer>
      <Stack.Navigator
        screenOptions={{
          animationEnabled: true, // Disabling page transition animations
        }}>
        <Stack.Screen name="ScrollViewA" component={ScrollViewA} />
        <Stack.Screen name="ScrollViewB" component={ScrollViewB} />
      </Stack.Navigator>
    </NavigationContainer>
  );
};
export default App;

const styles = StyleSheet.create({
  view: {
    flex: 1,
    backgroundColor: '#fff',
  },
  container: {
    flex: 1,
    justifyContent: 'center',
    padding: 16,
  },
  input: {
    height: 40,
    borderColor: 'gray',
    borderWidth: 1,
    marginBottom: 20,
    paddingHorizontal: 8,
    borderRadius: 4,
  },
});
