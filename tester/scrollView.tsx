import React, {forwardRef, useMemo, useRef} from 'react';
import {Animated as RNAnimated, ScrollView, View} from 'react-native';
import {useAnimatedRef} from 'react-native-reanimated';
import {ScrollViewContext} from './ScrollViewContext';

const AnimatedScrollView = RNAnimated.createAnimatedComponent(ScrollView);

const _ScrollView = forwardRef((props = {}, ref) => {
  const scrollOffset = useRef(new RNAnimated.Value(0)).current;

  const scrollViewRef = useAnimatedRef();

  const contextValue = useMemo(() => {
    return {
      gestureRef: scrollViewRef,
      scrollOffset,
    };
  }, [scrollOffset, scrollViewRef]);

  const scrollHandler = RNAnimated.event(
    [{nativeEvent: {contentOffset: {y: scrollOffset}}}],
    {
      useNativeDriver: true,
      listener: event => {},
    },
  );

  return (
    <View style={{flex: 1}}>
      <AnimatedScrollView
        {...props}
        style={props.style}
        ref={scrollViewRef}
        onScroll={scrollHandler}>
        <ScrollViewContext.Provider value={contextValue}>
          {props.children}
        </ScrollViewContext.Provider>
      </AnimatedScrollView>
    </View>
  );
});
_ScrollView.displayName = 'MpxScrollView';
export default _ScrollView;
