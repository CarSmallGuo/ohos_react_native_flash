import React, {useEffect, useRef, useState} from 'react';
import {
  Animated,
  SafeAreaView,
  ScrollView,
  StatusBar,
  Text,
  View,
  StyleSheet,
  TouchableOpacity,
  DimensionValue,
  ViewProps,
  Modal,
} from 'react-native';
import {Button} from '../components';

export function SafeAreaViewExample() {
  const [isStatusBarHidden, setIsStatusBarHidden] = useState(false);

  return (
    <>
      <StatusBar hidden={isStatusBarHidden} />
      <SafeAreaView
        style={{
          paddingTop: 300,
          backgroundColor: 'pink',
          flex: 1,
          alignItems: 'center',
          justifyContent: 'center',
        }}
        collapsable={false}>
        <View
          style={{
            backgroundColor: 'purple',
            width: 250,
            height: 250,
            flex: 1,
            alignItems: 'center',
          }}
          collapsable={false}>
          <View
            style={{backgroundColor: 'green', width: 150, height: 150}}
            collapsable={false}>
            <Button
              onPress={() => {
                setIsStatusBarHidden(prev => !prev);
              }}
              label="Toogle Status Bar"
            />
          </View>
        </View>
      </SafeAreaView>
    </>
  );
}

// The following example demonstrates the use of SafeAreaView with edge cases
// such as nested SafeAreaView, SafeAreaView with insets, and SafeAreaView with
// animation (and outside the viewport)
// To best way to test these edge cases is to replace App.tsx content with this
// but keep in my mind that the safe area insets are not applied on first render
export const SafeAreaViewEdgeCases = () => {
  const slideAnim = useRef(new Animated.Value(0)).current; // Initial value for Y-axis position

  useEffect(() => {
    // Start the animation on component mount
    Animated.timing(slideAnim, {
      toValue: 1,
      duration: 500,
      useNativeDriver: true,
    }).start();
  }, [slideAnim]);

  const slideIn = () => {
    Animated.timing(slideAnim, {
      toValue: 1,
      duration: 500,
      useNativeDriver: true,
    }).start();
  };

  const slideOut = () => {
    Animated.timing(slideAnim, {
      toValue: 0,
      duration: 500,
      useNativeDriver: true,
    }).start();
  };

  const translateY = slideAnim.interpolate({
    inputRange: [0, 1],
    outputRange: [168, 0], // 120 (+ 28) - remove 28px in App.tsx
  });

  return (
    <View
      style={{
        flex: 1,
      }}>
      <SafeAreaView
        id="TOP SAFE AREA - top and bottom padding"
        testID="TOP SAFE AREA - top and bottom padding"
        style={{backgroundColor: 'black', flex: 1, padding: 20}}>
        <View style={{flex: 1}}>
          <SafeAreaView
            id="TOP NESTED SAFE AREA - no paddings"
            testID="TOP NESTED SAFE AREA - no paddings"
            style={{backgroundColor: 'blue'}}>
            <View style={{padding: 16, backgroundColor: 'yellow'}}>
              <Text>
                This yellow area is wrapped with nested SafeAreaView (with blue
                background). Notice there is no blue background and no extra
                padding.
              </Text>
            </View>
          </SafeAreaView>
          <View style={{flex: 1, backgroundColor: 'lightblue', padding: 16}}>
            <Text>View with blue background - to remove this text</Text>
            <View style={{marginTop: 10, gap: 10}}>
              <Button label="Slide In" onPress={slideIn} />
              <Button label="Slide Out" onPress={slideOut} />
            </View>
            <ScrollView style={{backgroundColor: 'pink', marginVertical: 16}}>
              <View style={{borderWidth: 1, margin: 16, height: 500}}>
                <Text>View to make scroll view scrollable</Text>
              </View>
              <View style={{borderWidth: 1, margin: 16, height: 500}}>
                <Text>View to make scroll view scrollable</Text>
              </View>
              <SafeAreaView
                id="NESTED SAFE AREA IN SCROLL VIEW"
                testID="NESTED SAFE AREA IN SCROLL VIEW"
                style={{backgroundColor: 'blue'}}>
                <View
                  style={{
                    padding: 16,
                    backgroundColor: 'lightgreen',
                  }}>
                  <Text>
                    This green area is wrapper with nested SafeAreaView (with
                    blue background). Notice there is no blue background nor
                    extra padding.
                  </Text>
                </View>
              </SafeAreaView>
              <View style={{borderWidth: 1, margin: 16, height: 500}}>
                <Text>View to make scroll view scrollable</Text>
              </View>
            </ScrollView>
          </View>
          <SafeAreaView
            id="BOTTOM NESTED SAFE AREA"
            testID="BOTTOM NESTED SAFE AREA"
            style={{backgroundColor: 'blue'}}>
            <View
              style={{padding: 16, backgroundColor: 'lightgreen', height: 90}}>
              <Text>
                This green area is wrapper with nested SafeAreaView (with blue
                background). Notice there is no blue background nor extra
                padding.
              </Text>
            </View>
          </SafeAreaView>
        </View>
      </SafeAreaView>
      <Animated.View
        style={[
          {
            position: 'absolute',
            width: '100%',
            bottom: 0,
            overflow: 'hidden',
          },
          {transform: [{translateY}]},
        ]}>
        <View
          style={{
            backgroundColor: 'red',
            height: 140,
          }}>
          <SafeAreaView
            id="SAFE AREA INSIDE ANIMATED VIEW"
            testID="SAFE AREA INSIDE ANIMATED VIEW">
            <View
              style={{
                height: '100%', // 60px
                width: '100%',
                backgroundColor: 'yellow',
                padding: 16,
              }}>
              <Text>
                This yellow area is Animated.View and SafeAreaView(with red
                background) is placed inside the animated content. Notice there
                is no red background nor extra padding.
              </Text>
            </View>
          </SafeAreaView>
        </View>
      </Animated.View>
    </View>
  );
};

interface ContainerProps extends ViewProps {
  isScrollable: boolean;
}

const Container = ({isScrollable, children, style}: ContainerProps) => {
  const Component = isScrollable ? ScrollView : View;
  return <Component style={style}>{children}</Component>;
};

export const SafeAreaViewInModal = () => {
  const ViewTops = [0, 5, 10, 100];
  const PaddingTops = [0, 5, 10, 100];
  const ViewHeights: DimensionValue[] = ['100%', 'auto', 400, 827, 1200];
  const ViewBottoms = [0, 5, 10, 100];
  const PaddingBottoms = [0, 5, 10, 100];
  const [isStatusBarHidden, setIsStatusBarHidden] = useState(false);
  const [topIdx, setTopIdx] = useState(0);
  const [paddingTopIdx, setPaddingTopIdx] = useState(0);
  const [heightIdx, setHeightIdx] = useState(0);
  const [bottomIdx, setBottomIdx] = useState(0);
  const [paddingBottomIdx, setPaddingBottomIdx] = useState(0);
  const [isScrollable, setIsScrollable] = useState(false);
  const [visible, setVisible] = useState(false);

  return (
    <View style={{flex: 1}}>
      <StatusBar hidden={isStatusBarHidden} barStyle="dark-content" />
      <SafeAreaView>
        <View>
          <Text style={{color: 'white'}}>
            To fully demonstrate SafeAreaView's functionality, I've implemented
            the demo in a Modal. You can open the popup to see it in action.
            {'\n'}
            The SafeAreaView has a yellow background color, while its parent
            component has a white background and sibling components have green
            backgrounds. When there's no other content in the safe area (from
            sibling components or parent's padding) or when other content isn't
            tall enough to cover the safe area, the yellow background will fill
            the visible safe area space. Since the content area has a defined
            height, I recommend observing the safe area at the top of the mobile
            screen.
          </Text>
        </View>
        <Button label="Open Modal" onPress={() => setVisible(true)} />
      </SafeAreaView>
      <Modal
        visible={visible}
        animationType="slide"
        onRequestClose={() => setVisible(false)}>
        <View style={{flex: 1, justifyContent: 'flex-start'}}>
          <Container
            isScrollable={isScrollable}
            style={{
              paddingTop: PaddingTops[paddingTopIdx % 4],
              paddingBottom: PaddingBottoms[paddingBottomIdx % 4],
            }}>
            <View
              style={{
                width: '100%',
                height: ViewTops[topIdx % 4],
                backgroundColor: 'green',
              }}
            />
            <SafeAreaView style={{backgroundColor: 'yellow'}}>
              <View
                style={{
                  width: '100%',
                  height: ViewHeights[heightIdx % 5],
                  backgroundColor: 'pink',
                  paddingTop: 10,
                }}>
                <TouchableOpacity
                  onPress={() => {
                    setIsStatusBarHidden(!isStatusBarHidden);
                  }}>
                  <Text style={styles.buttonText}>
                    {isStatusBarHidden ? 'Show status bar' : 'Hide status bar'}
                  </Text>
                </TouchableOpacity>
                <TouchableOpacity
                  onPress={() => {
                    setPaddingTopIdx(paddingTopIdx + 1);
                  }}>
                  <Text
                    style={
                      styles.buttonText
                    }>{`Toggle padding top height, current height is: ${PaddingTops[paddingTopIdx % 4]}`}</Text>
                </TouchableOpacity>
                <TouchableOpacity
                  onPress={() => {
                    setTopIdx(topIdx + 1);
                  }}>
                  <Text
                    style={
                      styles.buttonText
                    }>{`Toggle top height, current height is: ${ViewTops[topIdx % 4]}`}</Text>
                </TouchableOpacity>
                <TouchableOpacity
                  onPress={() => {
                    setHeightIdx(heightIdx + 1);
                  }}>
                  <Text
                    style={
                      styles.buttonText
                    }>{`Toggle content height, current height: ${ViewHeights[heightIdx % 5]}`}</Text>
                </TouchableOpacity>
                <TouchableOpacity
                  onPress={() => {
                    setBottomIdx(bottomIdx + 1);
                  }}>
                  <Text
                    style={
                      styles.buttonText
                    }>{`Toggle bottom height, current height: ${ViewBottoms[bottomIdx % 4]}`}</Text>
                </TouchableOpacity>
                <TouchableOpacity
                  onPress={() => {
                    setPaddingBottomIdx(paddingBottomIdx + 1);
                  }}>
                  <Text
                    style={
                      styles.buttonText
                    }>{`Toggle padding bottom height, current height: ${PaddingBottoms[paddingBottomIdx % 4]}`}</Text>
                </TouchableOpacity>
                <TouchableOpacity
                  onPress={() => {
                    setIsScrollable(!isScrollable);
                  }}>
                  <Text style={styles.buttonText}>
                    {isScrollable
                      ? 'Toggle container → View'
                      : 'Toggle container → ScrollView'}
                  </Text>
                </TouchableOpacity>
                <TouchableOpacity
                  onPress={() => {
                    setVisible(false);
                  }}>
                  <Text style={styles.buttonText}>{'Close Modal'}</Text>
                </TouchableOpacity>
              </View>
            </SafeAreaView>
            <View
              style={{
                width: '100%',
                height: ViewBottoms[bottomIdx % 4],
                backgroundColor: 'green',
              }}
            />
          </Container>
        </View>
      </Modal>
    </View>
  );
};

/**
 * This demo tests if multiple nested SafeAreaViews in a ScrollView cause frame drops.
 * Currently, there is no way to determine whether the top or bottom of a SafeAreaView
 * is actually displayed within the safe area. According to the current logic,
 * when the ScrollView scrolls to the top or bottom,
 * it triggers changes in the paddingTop of the first SafeAreaView or the paddingBottom of the last one.
 * This causes the content height of the ScrollView to change dynamically.
 */
export const MultiSafeAreaViewInScrollView = () => {
  const [time, setTime] = useState(0);

  return (
    <ScrollView
      onContentSizeChange={() => {
        setTime(time + 1);
      }}>
      {new Array(50).fill(1).map((_, index) => (
        <SafeAreaView
          key={index}
          style={{backgroundColor: 'pink', marginBottom: 10}}>
          <View style={{height: 50, backgroundColor: 'yellow'}}>
            <Text>{time}</Text>
          </View>
        </SafeAreaView>
      ))}
    </ScrollView>
  );
};

const styles = StyleSheet.create({
  buttonText: {
    width: '100%',
    paddingHorizontal: 10,
    paddingVertical: 16,
    color: 'white',
    backgroundColor: 'black',
    marginBottom: 10,
  },
});
