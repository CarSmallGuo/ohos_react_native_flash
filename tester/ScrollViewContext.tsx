import {createContext} from 'react';
import {Animated} from 'react-native';

export const ScrollViewContext = createContext({
  gestureRef: null,
  scrollOffset: new Animated.Value(0),
});
