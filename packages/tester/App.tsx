import React, {useState, useRef} from 'react';
import {
  SafeAreaView,
  ScrollView,
  StatusBar,
  StyleSheet,
  View,
} from 'react-native';
import * as exampleByName from './examples';
import {NavigationContainer, Page} from './components';
import {Benchmarker, DeepTree, SierpinskiTriangle} from './benchmarks';
import {PortalHost, PortalProvider} from '@gorhom/portal';
import * as testSuiteByName from './tests';
import {Tester} from '@rnoh/testerino';
import {Environment} from './contexts';
import {TextInput, Text} from 'react-native';
import {
  FlatList,
  Platform,
  Switch,
  TouchableWithoutFeedback,
  TextStyle,
  PanResponder,
} from 'react-native';

const {TesterExample, SequentialTester, ...remainingExampleByName} =
  exampleByName;

function App() {
  const [fontSize, setFontSize] = useState(20);
  const [fontStyleIdx, setFontStyleIdx] = useState(0);
  const [fontWeightIdx, setFontWeightIdx] = useState(0);
  const [lineHeight, setLineHeight] = useState(24);
  const [textAlignIdx, setTextAlignIdx] = useState(0);
  const [textDecorationLineIdx, setTextDecorationLineIdx] = useState(0);
  const [includeFontPadding, setIncludeFontPadding] = useState(false);
  const [textVerticalAlignIdx, setTextVerticalAlignIdx] = useState(0);
  const [fontVariantIdx, setFontVariantIdx] = useState(0);
  const [letterSpacing, setLetterSpacing] = useState(0);
  const [textDecorationStyleIdx, setTextDecorationStyleIdx] = useState(0);
  const [textTransformIdx, setTextTransformIdx] = useState(0);
  const [writingDirectionIdx, setWritingDirectionIdx] = useState(0);
  const [textShadowRadius, setTextShadowRadius] = useState(0);
  const [textShadowOffset, setTextShadowOffset] = useState({
    height: 0,
    width: 0,
  });
  const [, ...validFontVariants] = fontVariants;
  
  
  return (
        <SafeAreaView
          style={{flex: 1, justifyContent: 'center', alignItems: 'center'}}>
          <TextInput
            style={[styles.paragraph, {
              height: 40,
              width: 200,
              borderColor: 'gray',
              borderWidth: 1,
              color: 'yellow',

              // text style here, dzialaja dobrze:
              fontSize: fontSize,
              fontStyle: fontStyles[fontStyleIdx],
              fontWeight: fontWeights[fontWeightIdx],
              lineHeight,
              textAlign: textAlignments[textAlignIdx],
              textTransform: textTransformations[textTransformIdx], //pytanie czy jak na andoridzidzze?
              letterSpacing,
              textShadowOffset,
              textShadowRadius,


              //underlint through not implemented
              textDecorationLine: textDecorationLines[textDecorationLineIdx],

              //fontVariant nie dziala
              // fontVariant: ...

              //selectable props todo
              

            }]}
            placeholder="sss"
            placeholderTextColor="red"
            autoFocus={false}
            onSubmitEditing={() => console.log("[MYLOG] submittedd...")}> 
            fragment 0  
          </TextInput>
          <ScrollView style={{padding: 12}}>
          <View>
            <CustomStepper
              label="Font Size"
              value={fontSize}
              minimumValue={10}
              maximumValue={40}
              handleValueChange={setFontSize}
            />   
            <CustomPicker
              label="Font Style"
              data={fontStyles}
              currentIndex={fontStyleIdx}
              onSelected={setFontStyleIdx}
            />       
            <CustomPicker
              label="Font Weight"
              data={fontWeights}
              currentIndex={fontWeightIdx}
              onSelected={setFontWeightIdx}
            />            
            <CustomStepper
              label="Line Height"
              value={lineHeight}
              minimumValue={10}
              maximumValue={50}
              handleValueChange={setLineHeight}
            />   
            <CustomPicker
              label="Text Align"
              data={textAlignments}
              currentIndex={textAlignIdx}
              onSelected={setTextAlignIdx}
            />            
            <CustomPicker
              label="Text Decoration Line"
              data={textDecorationLines}
              currentIndex={textDecorationLineIdx}
              onSelected={setTextDecorationLineIdx}
            />            
            <CustomPicker
              label="Text Transform"
              data={textTransformations}
              currentIndex={textTransformIdx}
              onSelected={setTextTransformIdx}
            />
            <CustomPicker
              label="Font Variant"
              data={fontVariants}
              currentIndex={fontVariantIdx}
              onSelected={setFontVariantIdx}
            />            
            <CustomStepper
              label="Letter Spacing"
              value={letterSpacing}
              minimumValue={0}
              maximumValue={10}
              handleValueChange={setLetterSpacing}
            />             
            <CustomStepper
              label="Shadow Radius"
              value={textShadowRadius}
              minimumValue={0}
              maximumValue={10}
              handleValueChange={setTextShadowRadius}
            />                
            <CustomStepper  
              label="Shadow Offset width"
              value={textShadowOffset.width}
              minimumValue={0}
              maximumValue={10}
              handleValueChange={(val: number) =>
                setTextShadowOffset(prev => ({...prev, width: val}))
              }
            />
            <CustomStepper  
              label="Shadow Offset Height"
              value={textShadowOffset.height}
              minimumValue={0}
              maximumValue={10}
              handleValueChange={(val: number) =>
                setTextShadowOffset(prev => ({...prev, height: val}))
              }
            />                                        
          </View>
          </ScrollView>

        </SafeAreaView>
  );
}

type CustomStepperProps = {
  label: string;
  value: number;
  handleValueChange: (value: number) => void;
  step?: number;
  minimumValue?: number;
  maximumValue?: number;
};

const CustomStepper = ({
  label,
  value,
  handleValueChange,
  step = 1,
  minimumValue = 0,
  maximumValue = 100,
}: CustomStepperProps) => {
  const increase = () => {
    if (value + step <= maximumValue) {
      handleValueChange(value + step);
    }
  };

  const decrease = () => {
    if (value - step >= minimumValue) {
      handleValueChange(value - step);
    }
  };

  return (
    <>
      {label && (
        <Text style={styles.title}>{`${label} (${value.toFixed(2)})`}</Text>
      )}
      <View style={{flexDirection: 'row', alignItems: 'center'}}>
        <TouchableWithoutFeedback onPress={decrease}>
          <View style={styles.stepButton}>
            <Text style={styles.stepButtonText}>-</Text>
          </View>
        </TouchableWithoutFeedback>

        <Text style={{marginHorizontal: 12}}>{value.toFixed(2)}</Text>

        <TouchableWithoutFeedback onPress={increase}>
          <View style={styles.stepButton}>
            <Text style={styles.stepButtonText}>+</Text>
          </View>
        </TouchableWithoutFeedback>
      </View>
    </>
  );
};

type CustomPickerProps = {
  label: string;
  data?: ArrayLike<any> | null;
  currentIndex: number;
  onSelected: (index: number) => void;
};

const CustomPicker = ({
  label,
  data,
  currentIndex,
  onSelected,
}: CustomPickerProps) => {
  return (
    <>
      <Text style={styles.title}>{label}</Text>
      <View style={styles.wrapperHorizontal}>
        <FlatList
          horizontal
          data={data}
          keyExtractor={item => String(item)}
          renderItem={({item, index}: {item: string; index: number}) => {
            const selected = index === currentIndex;
            return (
              <TouchableWithoutFeedback onPress={() => onSelected(index)}>
                <View
                  style={[
                    styles.itemStyleHorizontal,
                    selected && styles.itemSelectedStyleHorizontal,
                  ]}>
                  <Text
                    style={{
                      textAlign: 'center',
                      color: selected ? 'black' : 'grey',
                      fontWeight: selected ? 'bold' : 'normal',
                    }}>
                    {item + ''}
                  </Text>
                </View>
              </TouchableWithoutFeedback>
            );
          }}
        />
      </View>
    </>
  );
};

const fontStyles = ['normal', 'italic'];
const fontVariants = [
  undefined,
  'small-caps',
  'oldstyle-nums',
  'lining-nums',
  'tabular-nums',
  'proportional-nums',
];
const fontWeights = [
  'normal',
  'bold',
  '100',
  '200',
  '300',
  '400',
  '500',
  '600',
  '700',
  '800',
  '900',
];
const textAlignments = ['auto', 'left', 'right', 'center', 'justify'];
const textDecorationLines = [
  'none',
  'underline',
  'line-through',
  'underline line-through',
];
const textDecorationStyles = ['solid', 'double', 'dotted', 'dashed'];
const textTransformations = ['none', 'uppercase', 'lowercase', 'capitalize'];
const textAlignmentsVertical = ['auto', 'top', 'bottom', 'center'];
const writingDirections = ['auto', 'ltr', 'rtl'];

const styles = StyleSheet.create({
  container: {
    flex: 1,
  },
  pargraphWrapper: {
    backgroundColor: 'black',
  },
  paragraph: {
    color: '#fff',
    textDecorationColor: 'yellow',
    textShadowColor: 'red',
    textShadowRadius: 1,
    padding: 24,
  },
  wrapperHorizontal: {
    justifyContent: 'center',
    color: 'black',
  },
  itemStyleHorizontal: {
    marginRight: 10,
    height: 50,
    padding: 8,
    borderWidth: 1,
    borderColor: 'grey',
    borderRadius: 8,
    textAlign: 'center',
    justifyContent: 'center',
  },
  itemSelectedStyleHorizontal: {
    borderWidth: 2,
    borderColor: '#06bcee',
  },
  platformContainer: {
    marginTop: 8,
    borderTopWidth: 1,
  },
  platformContainerTitle: {
    marginTop: 8,
  },
  title: {
    fontWeight: 'bold',
    marginVertical: 8,
  },
  stepButton: {
    borderWidth: 1,
    borderColor: 'grey',
    paddingVertical: 6,
    paddingHorizontal: 12,
    borderRadius: 6,
    backgroundColor: '#f4f4f4',
  },
  stepButtonText: {
    fontSize: 18,
    fontWeight: 'bold',
  },  
});

export default App;
