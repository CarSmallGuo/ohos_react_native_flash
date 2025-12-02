/* eslint-disable prettier/prettier */
import React, {useState, useRef} from 'react';
import {
  Text,
  StyleSheet,
  View,
  ScrollView,
  TextInput,
  TouchableOpacity,
} from 'react-native';

// base-text-component.js 最小化实现
class ZipCodeBaseComponent extends React.PureComponent {
  constructor(props) {
    super(props);
    this._maskHandler = {
      getValue: value => this._applyZipCodeMask(value),
      getKeyboardType: () => 'numeric',
      validate: () => true,
      getRawValue: value => value.replace(/\D/g, ''),
    };
  }

  _applyZipCodeMask(value) {
    if (value === '') return value;

    const numbers = value.replace(/\D/g, '');
    if (numbers.length <= 5) {
      return numbers;
    } else {
      return `${numbers.slice(0, 5)}-${numbers.slice(5, 8)}`;
    }
  }

  updateValue(text) {
    let maskedText = this._getMaskedValue(text);
    const rawText = this.props.includeRawValueInChangeText
      ? this._maskHandler.getRawValue(maskedText)
      : undefined;

    return {maskedText, rawText};
  }

  _getMaskedValue(value) {
    if (!value) return '';
    return this._maskHandler.getValue(value);
  }

  getDisplayValueFor(value) {
    return this._getMaskedValue(value);
  }
}

// text-input-mask.js 最小化实现
class ZipCodeTextInputMask extends ZipCodeBaseComponent {
  constructor(props) {
    super(props);
    this._inputElement = null;
  }

  getElement() {
    return this._inputElement;
  }

  _onChangeText(text) {
    const {maskedText, rawText} = this.updateValue(text);

    if (this.props.onChangeText) {
      this._trySetNativeProps(maskedText);
      this.props.onChangeText(maskedText, rawText);
    }
  }

  _trySetNativeProps(maskedText) {
    try {
      const element = this.getElement();
      element.setNativeProps && element.setNativeProps({text: maskedText});
    } catch (error) {
      // silent
    }
  }

  render() {
    console.log('ttt this.props.value', this.props.value);
    return (
      <TextInput
        ref={ref => {
          if (ref) {
            this._inputElement = ref;
          }
        }}
        keyboardType="numeric"
        {...this.props}
        onChangeText={text => this._onChangeText(text)}
        // value={this.getDisplayValueFor(this.props.value)}
        value={this.props.value}
      />
    );
  }
}

// Demo 组件
export const MaskedTextDemo2 = () => {
  const [code, setCode] = useState('');
  const [rawCode, setRawCode] = useState('');

  const handleCodeChange = (maskedText, rawText) => {
    setCode(maskedText);
    setRawCode(rawText || '');
  };

  return (
    <ScrollView style={styles.container}>
      <Text style={styles.sectionTitle}>ZipCode 最小化库实现</Text>
      <Text style={styles.title}>ZipCode 测试 (最小化库实现)</Text>
      <ZipCodeTextInputMask
        value={code}
        onChangeText={handleCodeChange}
        style={styles.input}
        placeholder="输入邮政编码"
      />
      <Text>格式化值: {code}</Text>
      <Text>原始值: {rawCode}</Text>

      <View style={styles.testCases}>
        <Text style={styles.testTitle}>测试用例：</Text>
        <Text>输入 "123" → 期望: "123"</Text>
        <Text>输入 "12345" → 期望: "12345"</Text>
        <Text>输入 "123456" → 期望: "12345-6"</Text>
        <Text>输入 "12345678" → 期望: "12345-678"</Text>
      </View>
    </ScrollView>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    padding: 16,
  },
  sectionTitle: {
    fontSize: 18,
    fontWeight: 'bold',
    marginTop: 20,
    marginBottom: 10,
    color: '#333',
  },
  title: {
    fontSize: 16,
    fontWeight: 'bold',
    marginTop: 16,
  },
  input: {
    height: 40,
    borderColor: '#ccc',
    borderWidth: 1,
    marginVertical: 8,
    paddingHorizontal: 8,
    backgroundColor: 'white',
  },
  note: {
    fontSize: 12,
    color: '#666',
    marginTop: 8,
    backgroundColor: '#f5f5f5',
    padding: 8,
    borderRadius: 4,
  },
  testCases: {
    marginTop: 16,
    padding: 12,
    backgroundColor: '#e8f4fd',
    borderRadius: 6,
  },
  testTitle: {
    fontWeight: 'bold',
    marginBottom: 8,
  },
});

// 模块导出信息
export const displayName = 'ReactNativeMaskedText';
export const framework = 'React';
export const category = 'UI';
export const title = 'react-native-masked-text';
export const documentationURL =
  'https://github.com/bhrott/react-native-masked-text';
export const description = 'React Native Masked Text - ZipCode 最小化库实现';

export const examples = [
  {
    title: 'react-native-masked-text',
    description: 'ZipCode 最小化库实现测试',
    render: function (): any {
      return <MaskedTextDemo2 />;
    },
  },
];
