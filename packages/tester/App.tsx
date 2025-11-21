import React, {useState} from 'react';
import {View} from 'react-native';
import {DeepTree} from './benchmarks';

function App() {
  const [isVisible, setIsVisible] = useState(false);

  return (
    <View style={{flex: 1, padding: 16, paddingTop: 64}}>
      <View
        style={{backgroundColor: 'purple', width: 64, height: 64}}
        onTouchEnd={() => {
          setIsVisible(prev => !prev);
        }}
      />
      {isVisible && <DeepTree breadth={5} depth={4} id={0} wrap={1} />}
    </View>
  );
}

export default App;
