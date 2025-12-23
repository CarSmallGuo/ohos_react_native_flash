import React, {Component} from 'react';
import {AppRegistry, TextInput} from 'react-native';

export default class  InputItem extends Component {
  constructor(props) {
    super(props);

    this.state = {
      contentText: '',
      formatContent: '',
    };
  }

  _bankNumFormat = pan => {
    if (!pan) {
      return '';
    }
    return pan.replace(/[ \f\t\v]/g, '').replace(/(\d{4})(?=\d)/g, '$1 ');
  };

  _removeAllSpace(str) {
    return str.replace(/\s+/g, '');
  }

  _removeAllLine(str) {
    return str.replace(/-+/g, '');
  }

  contextChangeText(contentText) {
    let strContent = '';
    if (contentText) {
      strContent = this._removeAllSpace(contentText);
    }
    if (strContent) {
      strContent = this._removeAllLine(strContent);
    }

    this.setState({contentText: strContent, formatContent: contentText});
  }

  render() {
    return (
      <TextInput
        style={{
          backgroundColor: 'yellow',
          height: 50,
          padding: 10,
          marginTop: 30,
        }}
        placeholder={'点击输入文案'}
        value={this.state.formatContent}
        onChangeText={text => {
          this.contextChangeText(text);
        }}
        onSelectionChange={e => {
          this.cursorPostion = e?.nativeEvent?.selection?.start || 0;
        }}
        clearButtonMode="while-editing"
        onEndInput={content => {
          this.setState({
            formatContent: this._bankNumFormat(this.state.contentText),
          });
          this.props.onEndInput &&
            typeof this.props.onEndInput === 'function' &&
            this.props.onEndInput(content);
        }}
      />
    );
  }
}

