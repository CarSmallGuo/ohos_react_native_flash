import React, { useRef, useImperativeHandle, forwardRef } from 'react';
import RNOHScrollView from '@react-native-oh/react-native-harmony/Libraries/Components/ScrollView/ScrollView';

const ScrollView = forwardRef((props, ref) => {
  const scrollViewRef = useRef(null);

  useImperativeHandle(ref, () => ({
    scrollWithoutAnimationTo: (y, x) => {
      console.log('Scrolling without animation to:', { x, y });
      scrollViewRef.current?.scrollTo({ x, y, animated: false });
    },
    ...scrollViewRef.current
  }));

  return <RNOHScrollView ref={scrollViewRef} {...props} />;
});

ScrollView.displayName = 'ScrollView';
ScrollView.Context = RNOHScrollView.Context;
export default ScrollView;