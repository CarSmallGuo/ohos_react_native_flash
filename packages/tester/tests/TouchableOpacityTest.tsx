import {
  ScrollView,
  Text,
  TouchableOpacity,
  View,
  ViewProps,
} from 'react-native';
import {TestSuite} from '@rnoh/testerino';
import {createRef, forwardRef, useState} from 'react';
import {TestCase} from '../components';
import {useEnvironment} from '../contexts';

export const TouchableOpacityTest = () => {
  const [pressCountOpacity, setPressCountOpacity] = useState(0);
  const [onLayoutTestText, setOnLayoutTestText] = useState('');
  const {
    env: {driver},
  } = useEnvironment();
  return (
    <TestSuite name="TouchableOpacity">
      <TestCase.Example itShould="make the text less visible on press">
        <TouchableOpacity onPress={() => {}}>
          <PressMe />
        </TouchableOpacity>
      </TestCase.Example>
      <TestCase.Example itShould="make the text slightly less visible on press (activeOpacity)">
        <TouchableOpacity activeOpacity={0.5} onPress={() => {}}>
          <PressMe />
        </TouchableOpacity>
      </TestCase.Example>
      <TestCase.Example itShould="show number of presses on press">
        <TouchableOpacity
          onPress={() => setPressCountOpacity(pressCountOpacity + 1)}>
          <PressMe endLabel={pressCountOpacity} />
        </TouchableOpacity>
      </TestCase.Example>
      <TestCase.Example itShould="render disabled">
        <TouchableOpacity disabled>
          <PressMe endLabel={'disabled'} />
        </TouchableOpacity>
      </TestCase.Example>
      <TestCase.Example itShould="show layout data onLayout">
        <TouchableOpacity
          onLayout={event => {
            setOnLayoutTestText(JSON.stringify(event.nativeEvent.layout));
          }}>
          <PressMe style={{height: 100}} endLabel={onLayoutTestText} />
        </TouchableOpacity>
      </TestCase.Example>
      <TestCase.Example itShould="show square (red background, white border, rounded corners)">
        <TouchableOpacity
          style={{
            backgroundColor: 'rgb(255, 0, 0)',
            width: 100,
            height: 100,
            borderWidth: 3,
            borderColor: 'white',
            borderTopLeftRadius: 10,
            borderTopRightRadius: 20,
            borderBottomRightRadius: 30,
            borderBottomLeftRadius: 40,
          }}>
          <PressMe />
        </TouchableOpacity>
      </TestCase.Example>
      <TestCase.Automated
        itShould="Gray square does not trigger onPress when pressed and dragged; yellow square does not trigger onScroll."
        tags={['sequential']}
        initialState={{
          pressIn: 0,
          pressed: 0,
          scrolled: 0,
          ref: createRef<React.ElementRef<typeof ScrollView>>(),
        }}
        arrange={({state, setState, done}) => {
          return (
            <ScrollViewNestedInTouchableOpacity
              ref={state.ref}
              onPressIn={() => {
                setState(prev => ({...prev, pressIn: prev.pressIn + 1}));
              }}
              onPress={() => {
                setState(prev => ({...prev, pressed: prev.pressed + 1}));
                done();
              }}
              onScrollEndDrag={() => {
                setState(prev => ({...prev, scrolled: prev.scrolled + 1}));
              }}
            />
          );
        }}
        act={async ({state}) => {
          await driver?.swipe({
            ref: state.ref,
            fromOffset: {x: 120, y: 40},
            toOffset: {x: 40, y: 40},
          });
          await driver?.swipe({
            ref: state.ref,
            fromOffset: {x: 90, y: 40},
            toOffset: {x: 40, y: 40},
          });
        }}
        assert={({expect, state}) => {
          expect(state.pressIn).to.be.eq(1);
          expect(state.pressed).to.be.eq(1);
          expect(state.scrolled).to.be.eq(1);
        }}
      />
    </TestSuite>
  );
};

function PressMe(props: ViewProps & {endLabel?: string | number}) {
  return (
    <View {...props} style={[{padding: 16, borderWidth: 1}, props.style]}>
      <Text style={{color: 'blue', height: 'auto', width: '100%'}}>
        Press me{props.endLabel !== undefined ? ` (${props.endLabel})` : ''}
      </Text>
    </View>
  );
}

const ScrollViewNestedInTouchableOpacity = forwardRef<
  ScrollView,
  {
    onPress: () => void;
    onPressIn: () => void;
    onScrollEndDrag: () => void;
  }
>((props, ref) => {
  return (
    <TouchableOpacity onPress={() => props.onPress()}>
      <ScrollView
        ref={ref}
        horizontal
        showsHorizontalScrollIndicator={false}
        onScrollEndDrag={() => {
          props.onScrollEndDrag();
        }}>
        <View
          style={{
            flex: 1,
            justifyContent: 'center',
            flexDirection: 'row',
            paddingHorizontal: 8,
          }}>
          {[0, 1, 2, 3, 4, 5, 6, 7, 8, 9].map(value => {
            return value % 2 ? (
              <View
                key={value}
                style={{
                  width: 88,
                  height: 88,
                  marginRight: 8,
                  backgroundColor: '#dddd0' + value,
                }}>
                <Text>{value}</Text>
              </View>
            ) : (
              <TouchableOpacity
                key={value}
                onPressIn={() => props.onPressIn()}
                style={{
                  width: 88,
                  height: 88,
                  marginRight: 8,
                  backgroundColor: '#ddddd' + value,
                }}>
                <Text>{value}</Text>
              </TouchableOpacity>
            );
          })}
        </View>
      </ScrollView>
    </TouchableOpacity>
  );
});
