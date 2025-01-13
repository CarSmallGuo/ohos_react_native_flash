import React from 'react';
import {
  View,
  TextInput,
  Image,
  StyleSheet,
  Pressable,
} from 'react-native';
const SearchBar = () => {
  return (
    <View style={styles.searchContainer}>
      <View style={styles.backgroundSearch}>
        <Pressable
          onPress={() => {
            console.log('搜索按钮点击');
          }}>
          <Image
            source={require('../../../assets/search.png')}
            style={styles.icon}
          />
        </Pressable>
        <TextInput
          style={styles.input}
          placeholder="搜索..."
          placeholderTextColor="rgba(0, 0, 0, 0.6)"
          underlineColorAndroid="#e5e7e9"
        />
      </View>
    </View>
  );
};

const styles = StyleSheet.create({
  container: {
    backgroundColor: '#ADD8E6',
  },
  searchContainer: {
    flexDirection: 'row',
    alignItems: 'center',
    justifyContent: 'space-between',
    borderRadius: 24,
    backgroundColor: 'rgba(0, 0, 0, 0.05)',
    margin: 8,
    marginLeft: 16,
    marginRight: 16,
  },
  input: {
    flex: 0.9,
    height: 40,
    width: 120,
    fontSize: 16,
  },
  icon: {
    width: 16,
    height: 16,
    marginRight: 8,
  },
  backgroundSearch: {
    flex: 1,
    flexDirection: 'row',
    justifyContent: 'center',
    alignItems: 'center',
  },
});

export default SearchBar;
