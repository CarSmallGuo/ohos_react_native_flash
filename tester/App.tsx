/* eslint-disable react-native/no-inline-styles */
import React, {
  useState,
  forwardRef,
  useMemo,
  useRef,
  useContext,
  createContext,
  RefObject,
} from 'react';
import {
  StyleSheet,
  Text,
  TouchableOpacity,
  View,
  Animated,
  ScrollView,
  useAnimatedValue,
  ViewStyle,
} from 'react-native';

const ScrollViewContext = createContext({
  ref: null as RefObject<ScrollView> | null,
  scrollOffset: new Animated.Value(0),
});

const TAB_CONTENT_BY_ID = {
  1: 'tab1',
  2: 'tab2',
} as const;

type TAB_CONTENT_ID = keyof typeof TAB_CONTENT_BY_ID;

const TAB_HEIGHT_DIFF = 512;
const TAB_MENU_HEIGHT = 64;

const App = () => {
  const [currentTabId, setCurrentTabId] = useState<TAB_CONTENT_ID>(1);
  const [tabContent, setTabContent] = useState(TAB_CONTENT_BY_ID[currentTabId]);
  const [tabHeightById] = useState({
    1: 800,
    2: 800 + TAB_HEIGHT_DIFF,
  });

  const onTabPress = (contentId: TAB_CONTENT_ID) => {
    setTabContent(TAB_CONTENT_BY_ID[contentId]);
    setCurrentTabId(contentId);
    console.log('@@@onTabPress');
  };

  return (
    <View style={styles.root}>
      <CustomScrollView
        style={{
          flex: 1,
          marginTop: 84,
          width: '100%',
          height: '100%',
          backgroundColor: 'red',
        }}>
        <View style={styles.gap} />
        <StickyHeader style={styles.tabMenu}>
          <TouchableOpacity
            style={styles.tabItem}
            onPress={() => onTabPress(1)}>
            <Text style={styles.tabItemText}>111</Text>
          </TouchableOpacity>
          <TouchableOpacity
            style={styles.tabItem}
            onPress={() => onTabPress(2)}>
            <Text style={styles.tabItemText}>222</Text>
          </TouchableOpacity>
        </StickyHeader>

        <View
          style={[
            styles.tabContentContainer,
            {height: tabHeightById[currentTabId]},
          ]}>
          <Text style={styles.tabContentText}>{tabContent} (256)</Text>
          <View style={{height: 64, backgroundColor: 'green'}} />
          <View style={{height: 64, backgroundColor: 'yellow'}} />
          <View style={{height: 64, backgroundColor: 'green'}} />
          <View style={{height: 64, backgroundColor: 'yellow'}} />
        </View>
      </CustomScrollView>
    </View>
  );
};

const AnimatedScrollView = Animated.createAnimatedComponent(ScrollView);

const CustomScrollView = forwardRef<any, {style?: ViewStyle; children?: any}>(
  (props = {}, _ref) => {
    const scrollOffset = useRef(new Animated.Value(0)).current;
    const scrollViewRef = useRef<ScrollView>(null);

    const scrollViewContextValue = useMemo(() => {
      return {
        ref: scrollViewRef,
        scrollOffset,
      };
    }, [scrollOffset, scrollViewRef]);

    const onAnimatedScrollViewScroll = useRef(
      Animated.event([{nativeEvent: {contentOffset: {y: scrollOffset}}}], {
        useNativeDriver: true,
        listener: _e => {
          // console.log((e.nativeEvent as any).contentOffset.y);
        },
      }),
    );

    return (
      <View style={{flex: 1}}>
        <AnimatedScrollView
          {...props}
          style={props.style}
          ref={scrollViewRef}
          onScroll={onAnimatedScrollViewScroll.current}>
          <ScrollViewContext.Provider value={scrollViewContextValue}>
            {props.children}
          </ScrollViewContext.Provider>
        </AnimatedScrollView>
      </View>
    );
  },
);
CustomScrollView.displayName = 'CustomScrollView';

const StickyHeader = forwardRef<any, {style?: ViewStyle; children?: any}>(
  (props = {}, _ref) => {
    const {style} = props;
    const scrollViewContext = useContext(ScrollViewContext);
    const {scrollOffset} = scrollViewContext;
    const headerRef = useRef<View>(null);

    const headerTopOffsetRelativeToScrollView = useAnimatedValue(0);

    function onLayout() {
      if (headerRef.current) {
        const scrollViewRef = scrollViewContext.ref;
        if (scrollViewRef && scrollViewRef.current) {
          headerRef.current.measureLayout(
            scrollViewRef.current,
            (left, top) => {
              Animated.timing(headerTopOffsetRelativeToScrollView, {
                toValue: top,
                duration: 0,
                useNativeDriver: true,
              }).start();
            },
          );
        }
      }
    }

    const animatedStyle = useMemo(() => {
      const translateY = Animated.subtract(
        scrollOffset,
        headerTopOffsetRelativeToScrollView,
      ).interpolate({
        inputRange: [0, 1],
        outputRange: [0, 1],
        extrapolateLeft: 'clamp',
        extrapolateRight: 'extend',
      });

      return {
        transform: [{translateY}],
      };
    }, [scrollOffset, headerTopOffsetRelativeToScrollView]);

    return (
      <Animated.View
        nativeID={'StickyHeader'}
        {...props}
        onLayout={onLayout}
        ref={headerRef}
        style={[styles.stickyHeaderContentContainer, style, animatedStyle]}
      />
    );
  },
);

StickyHeader.displayName = 'StickyHeader';

const styles = StyleSheet.create({
  root: {
    backgroundColor: '#F5F7FA',
    height: '100%',
    width: '100%',
  },
  gap: {
    height: 256,
    backgroundColor: 'purple',
  },
  tabMenu: {
    display: 'flex',
    flexDirection: 'row',
    justifyContent: 'center',
    height: TAB_MENU_HEIGHT,
    width: '100%',
    backgroundColor: 'pink',
  },
  tabItem: {
    justifyContent: 'center',
    alignItems: 'center',
    width: '33%',
    height: TAB_MENU_HEIGHT,
    borderWidth: 1,
    borderColor: 'red',
  },
  tabItemText: {
    color: 'black',
  },
  tabContentContainer: {
    flex: 1,
    backgroundColor: 'blue',
    position: 'relative',
    zIndex: -1,
  },
  stickyHeaderContentContainer: {
    width: '100%',
    zIndex: 10,
    position: 'relative',
  },
  tabContentText: {
    color: 'black',
    padding: 10,
    height: 256,
    backgroundColor: 'cyan',
    textAlignVertical: 'center',
    borderTopWidth: 1,
  },
});

export default App;
