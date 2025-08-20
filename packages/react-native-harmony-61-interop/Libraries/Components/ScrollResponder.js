import React, { Component } from 'react';
import RNOHScrollView from '@react-native-oh/react-native-harmony/Libraries/Components/ScrollView/ScrollView';

class ScrollResponder extends Component {
  static Mixin = RNOHScrollView.ScrollResponderMixin;
}

export default ScrollResponder;