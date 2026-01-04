import React from 'react';
import { View, TextInput, Button, Text } from 'react-native';

class TextInputWithDefaultValueExample extends  React.Component {
    state = {
        text: '110'
    };

    handleTextChange = (text) => {
        this.setState({ text });
    };

    handleStartTimer = () => {
        this.setState({ text: '切换' });
    };

    render() {
        return (
            <View style={{ width: 200, height: 260, backgroundColor: 'red', padding: 8 }}>
                <TextInput
                    style={{ flex: 1, height: 200, backgroundColor: '#fff', paddingHorizontal: 8 }}
                    defaultValue={this.state.text}
                    // value={this.state.text} // 这个也不行
                    onChangeText={this.handleTextChange}
                />
                <View style={{ marginTop: 8 }}>
                    <Button title="填充" onPress={this.handleStartTimer} />
                </View>
                <Text style={{ marginTop: 6, color: '#fff', fontSize: 12 }}>
                    当前 state.text: {String(this.state.text)}
                </Text>
            </View>
        );
    }
}

export default TextInputWithDefaultValueExample;