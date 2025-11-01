import {Animated} from 'react-native';
import {TestCase} from '../../components';
import {AnimatedValueTestCore as AnimatedValueTestCore} from './AnimatedValueTestCore';
import {SimpleText} from 'react-native-harmony-sample-package';
import {useEffect, useRef} from 'react';
import {TestSuite} from '@rnoh/testerino';

const AnimatedSimpleText = Animated.createAnimatedComponent(SimpleText);

export const AnimatedValueTest = () => {
  return (
    <TestSuite name="Animated.Value">
      <AnimatedValueTestCore />
      <TestCase.Automated
        tags={['sequential']}
        itShould="interpolate numbers detected in a string"
        initialState={new Set<number>()}
        arrange={({state}) => {
          return (
            <StringInterpolationExample
              onTextChange={text => {
                const value = parseFloat(text.replace('foo', ''));
                state.add(value);
              }}
            />
          );
        }}
        act={({done}) => {
          setTimeout(done, 256);
        }}
        assert={({expect, state}) => {
          expect(state.size).to.be.greaterThan(25);
        }}
      />
    </TestSuite>
  );
};

const StringInterpolationExample = ({
  onTextChange,
}: {
  onTextChange: (text: string) => void;
}) => {
  const animValueRef = useRef(new Animated.Value(0));
  const interpolatedAnimValueRef = useRef(
    animValueRef.current.interpolate({
      inputRange: [0, 1],
      outputRange: ['0foo', '100foo'],
    }),
  );

  useEffect(() => {
    Animated.loop(
      Animated.sequence([
        Animated.timing(animValueRef.current, {
          toValue: 1,
          duration: 1000,
          useNativeDriver: true,
        }),
        Animated.timing(animValueRef.current, {
          toValue: 0,
          duration: 1000,
          useNativeDriver: true,
        }),
      ]),
    ).start();
  }, [animValueRef]);

  return (
    <Animated.View
      style={{
        justifyContent: 'center',
        alignItems: 'center',
        height: 64,
      }}>
      <AnimatedSimpleText
        style={{height: 64, width: '64%'}}
        text={interpolatedAnimValueRef.current}
        onTextChange={onTextChange}
      />
    </Animated.View>
  );
};
