import React, {useState, useRef} from 'react';
import {
  Animated,
  TextInput,
  View,
  TouchableOpacity,
  StyleSheet,
  Text,
  Button,
  Switch,
} from 'react-native';

let count = 0;
function PageA({onNavigate}) {
  return (
    <View style={[styles.view]}>
      <TouchableOpacity onPress={onNavigate}>
        <Text style={{backgroundColor: '#eee', height: 40, fontSize: 18}}>
          跳转页面
        </Text>
      </TouchableOpacity>
    </View>
  );
}

function PageB({onNavigateBack}) {
  return (
    <View style={[styles.view]}>
      <Button title="返回页面 A" onPress={onNavigateBack} />
      <Text style={{fontSize: 30, color: '#333'}}>other text1</Text>
      <Text style={{fontSize: 30, color: '#333'}}>other text2</Text>
      <Text style={{fontSize: 30, color: '#333'}}>other text3</Text>
      <Text style={{fontSize: 30, color: '#333'}}>other text4</Text>
      <TextInput
        style={styles.input}
        onFocus={() => {
          console.log('focus in pageb');
        }}
      />
    </View>
  );
}

const App = () => {
  const [currentPage, setCurrentPage] = useState('A');
  const [animatedEnable, setAnimatedEnable] = useState(true);
  const fadeAnim = useRef(new Animated.Value(1)).current;

  const runAnimated = (currentPage: string) => {
    if (!animatedEnable) {
      return setCurrentPage(currentPage);
    }
    const duration = 50;
    return Animated.timing(fadeAnim, {
      toValue: 0,
      duration,
      useNativeDriver: true,
    }).start(() => {
      setCurrentPage(currentPage);
      Animated.timing(fadeAnim, {
        toValue: 1,
        duration,
        useNativeDriver: true,
      }).start();
    });
  };

  const navigateToPageB = () => {
    runAnimated('B');
  };

  const navigateToPageA = () => {
    runAnimated('A');
  };

  return (
    <View style={styles.container}>
      <View style={styles.switchText}>
        <Text>启用动画</Text>
        <Switch
          onChange={() => setAnimatedEnable(!animatedEnable)}
          value={animatedEnable}></Switch>
      </View>
      <Animated.View
        style={[styles.pageContainer, {opacity: fadeAnim}]}
        collapsable={false}>
        {currentPage === 'A' ? (
          <PageA onNavigate={navigateToPageB} />
        ) : (
          <PageB onNavigateBack={navigateToPageA} />
        )}
      </Animated.View>
    </View>
  );
};

const styles = StyleSheet.create({
  switchText: {
    flexDirection: 'row',
    paddingTop: 50,
    alignItems: 'center',
  },
  pageContainer: {
    flex: 1,
    backgroundColor: 'lightblue',
    marginTop: 100,
  },
  view: {
    flex: 1,
  },
  container: {
    flex: 1,
    justifyContent: 'center',
    padding: 16,
  },
  input: {
    height: 10,
    width: 10,
    borderColor: 'gray',
    borderWidth: 1,
    marginBottom: 20,
    paddingHorizontal: 8,
    borderRadius: 4,
  },
});

export default App;
