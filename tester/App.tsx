import React, {useState} from 'react';
import {
  Dimensions,
  StyleSheet,
  Text,
  TouchableOpacity,
  View,
} from 'react-native';
import _ScrollView from './scrollView';
import StickyHeader from './stickyHeader';

const App = () => {
  const {height, width} = Dimensions.get('screen');
  console.log('----------height', height, width);

  const obj = {
    1: 'tab1',
    2: 'tab2',
    3: 'tab3',
  };

  const [currentId, setCurrentId] = useState(1);
  const [content, setContent] = useState('tab1');
  const [heightValue] = useState({
    1: 800,
    2: 1100,
    3: 900,
  });

  const handleTap = id => {
    setContent(obj[id]);
    setCurrentId(id);
  };

  return (
    <View style={styles.rootView}>
      <Text>1111111111</Text>
      <_ScrollView style={[styles.container, {flex: 1, marginTop: 84}]}>
        <View style={styles.empty} />
        <StickyHeader style={styles.parkHead}>
          <TouchableOpacity style={styles.tab} onPress={() => handleTap(1)}>
            <Text style={styles.tabText}>111</Text>
          </TouchableOpacity>
          <TouchableOpacity style={styles.tab} onPress={() => handleTap(2)}>
            <Text style={styles.tabText}>222</Text>
          </TouchableOpacity>
          <TouchableOpacity style={styles.tab} onPress={() => handleTap(3)}>
            <Text style={styles.tabText}>333</Text>
          </TouchableOpacity>
        </StickyHeader>

        {/* Content */}
        <View style={[styles.content, {height: heightValue[currentId]}]}>
          <Text style={styles.contentText}>{content}</Text>
        </View>
      </_ScrollView>
    </View>
  );
};
const styles = StyleSheet.create({
  rootView: {
    backgroundColor: '#F5F7FA',
    height: '100%',
    width: '100%',
  },
  container: {
    width: '100%',
    height: '100%',
    backgroundColor: 'red',
  },
  empty: {
    height: 200,
    backgroundColor: 'pink',
  },
  park: {
    display: 'flex',
    flex: 1,
  },
  parkHead: {
    display: 'flex',
    flexDirection: 'row',
    justifyContent: 'center',
    height: 40,
    width: '100%',
    backgroundColor: 'pink',
  },
  tab: {
    justifyContent: 'center',
    alignItems: 'center',
    width: '33%',
    height: 40,
    borderWidth: 1,
    borderColor: 'red',
  },
  tabText: {
    color: 'black',
  },
  content: {
    flex: 1,
    backgroundColor: 'blue',
    position: 'relative',
    zIndex: -1,
  },
  contentText: {
    color: 'white',
    padding: 10,
  },
});

export default App;
