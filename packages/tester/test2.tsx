import React, {Component} from "react";
import {StyleSheet, Text, TextInput, View} from "react-native";

export default class InputItem extends Component {
    static defaultProps = {
        rowheight: 53,
    };

    constructor(props) {
        super(props);

        this.state = {
            contentText: '',
            formatContent: '',
        }
    }

    _bankNumFormat = (pan, splitLen, separator) => {
        if (!pan) return '';
        var formaterCard = pan.replace(/[ \f\t\v]/g, '').replace(/(\d{4})(?=\d)/g, "$1 ");
        return formaterCard;
    }

    _removeNotNumber(str) {
        if (str && typeof str === 'string') {
            return str.replace(/\D/g, '');
        }
        return '';
    }

    _removeAllSpace(str) {
        return str.replace(/\s+/g, "");
    }

    //去除-
    _removeAllLine(str) {
        return str.replace(/[-]+/g, "");
    }

    //去除表情符号
    _removeEmoji(str) {
        // return str.replace(/[^\u0020-\u007E\u00A0-\u00BE\u2E80-\uA4CF\uF900-\uFAFF\uFE30-\uFE4F\uFF00-\uFFEF\u0080-\u009F\u2000-\u201f\u2026\u2022\u20ac\r\n]/g,"");
        return str.replace(/[\uD83C|\uD83D|\uD83E][\uDC00-\uDFFF][\u200D|\uFE0F]|[\uD83C|\uD83D|\uD83E][\uDC00-\uDFFF]|[0-9|*|#]\uFE0F\u20E3|[0-9|#]\u20E3|[\u203C-\u3299]\uFE0F\u200D|[\u203C-\u3299]\uFE0F|[\u2122-\u2B55]|\u303D|[\A9|\AE]\u3030|\uA9|\uAE|\u3030/ig, "");
    }

    //去除 .  /   \   :   符号
    _removeSpecialCharcter(str) {
        return str.replace(/[\.\/\\\:]+/ig, "");
    }

    /**
     * 外部设置该组件的数据
     */
    _updateContentText = newText => {
        this.contextChangeText(newText);
    };

    contextChangeText(contentText) {

        let strContent = "";
        if (contentText) {
            strContent = this._removeAllSpace(contentText);
        }
        if (strContent) {
            strContent = this._removeAllLine(strContent);
        }
        //TODO TODO
        //TODO TODO 这是光标错乱后的代码，请华为同事帮忙分析
        setTimeout(() => {
            this.setState({contentText: strContent, formatContent: contentText});
        }, 0)

        //TODO TODO这是生产上的
        //this.setState({contentText: strContent, formatContent: contentText});

        if (this.props.cellType !== "userPhoneNumber") {
            //this.setState({formatContent: contentText});

            if (this.props.inputItemCallBack) {
                this.props.inputItemCallBack(contentText);
            }
        }
    }

    didEndEditing = editiingtype => {
        if (this.props.onEndEditing) {
            this.props.onEndEditing();
        }
    };

    _onTextInputEndEditing = event => {
        this.didEndEditing(this.props.cellType);
    };

    render() {
        return (
            <View style={[style.backgroundView, {backgroundColor: "transparent", height: this.props.rowheight}]}>
                {(
                    <View style={{
                        height: 1,
                        marginLeft: 15,
                        marginRight: 15,
                        backgroundColor: "#F5F5F5",
                        flex: 1
                    }}/>
                )}
                <View style={[style.container, {height: this.props.rowheight - 1}]}>
                    <Text
                        fontSize={14}
                        textContent={this.props.titleName}
                        style={style.cellTitleStyle}
                        textStyle={[style.cellTitleStyle]}
                    />
                    <TextInput
                        ref="transfertInfoTextInput"
                        style={[style.cellInputStyle, {
                            height: this.props.rowheight - 1,
                            padding: 0,
                            fontSize: 14,
                            color: '#332200',
                            lineHeight: 20,
                        }]}
                        placeholder={this.props.titlePlaceholder}
                        value={this.state.formatContent}
                        onChangeText={text => {
                            this.contextChangeText(text);
                        }}
                        onSelectionChange={(e) => {
                            this.cursorPostion = e?.nativeEvent?.selection?.start || 0;
                        }}
                        keyboardType={this.props.inputKeyboardType ? this.props.inputKeyboardType : "default"}
                        onEndEditing={this._onTextInputEndEditing}
                        onFocus={this._onTextFocus}
                        onBlur={this._onTextBlur}
                        editable={this.isInputable}
                        underlineColorAndroid="transparent"
                        maxLength={this.maxLength}
                        clearButtonMode="while-editing"
                        returnKeyType={"done"}
                        placeholderTextColor="#CCCCCC"
                        onEndInput={(content) => {
                            let fomaterCard = this._bankNumFormat(this.state.contentText);
                            this.setState({formatContent: fomaterCard});
                            this.props.onEndInput && typeof this.props.onEndInput === 'function' &&
                            this.props.onEndInput(content);
                        }}
                    />
                </View>
            </View>
        );
    }

    _onTextBlur = () => {
        this.setState({
            isOnFocus: false,
        })
    }
    _onTextFocus = () => {
        this.setState({
            isOnFocus: true
        })
        typeof this.props.onFocus === "function" && this.props.onFocus();
    }
}

const style = StyleSheet.create({
    backgroundView: {
        flex: 1,
    },
    container: {
        flexDirection: "row",
        paddingLeft: 18,
        alignItems: 'center'
    },
    subContainer: {
        flexDirection: "column",
        alignContent: "space-around"
    },
    cellTitleStyle: {
        alignSelf: "center",
        color: "#333333",
        width: 70,
        fontSize: 14,
        fontWeight: 'bold'

    },
    clearImgTouchStyle: {
        marginRight: 5,
        alignSelf: "center"
    },
    clearImgStyle: {
        height: 36,
        width: 36,
    },
    cellInputStyle: {
        flex: 1,
        marginLeft: 10,
        color: "#666666",
        fontSize: 14,
    },
});
