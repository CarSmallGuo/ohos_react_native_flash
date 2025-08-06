/**
 * Copyright (c) Facebook, Inc. and its affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 * @flow
 */
'use strict';

const RNTesterActions = require('./utils/RNTesterActions');
const RNTesterExampleContainer = require('./components/RNTesterExampleContainer');
const RNTesterExampleList = require('./components/RNTesterExampleList');
const RNTesterList = require('./utils/RNTesterList.harmony');
const RNTesterNavigationReducer = require('./utils/RNTesterNavigationReducer');
const React = require('react');
// const SnapshotViewIOS = require('./examples/Snapshot/SnapshotViewIOS.ios');
const URIActionMap = require('./utils/URIActionMap');
const {
  AppRegistry,
  BackHandler,
  Button,
  Linking,
  SafeAreaView,
  StyleSheet,
  Text,
  View,
  YellowBox,
  StatusBar,
} = require('react-native');

import type {RNTesterExample} from './types/RNTesterTypes';
import type {RNTesterAction} from './utils/RNTesterActions';
import type {RNTesterNavigationState} from './utils/RNTesterNavigationReducer';

type Props = {
  exampleFromAppetizeParams?: ?string,
};

// YellowBox.ignoreWarnings([
//   'Module RCTImagePickerManager requires main queue setup',
// ]);

const Header = ({onBack, title}: {onBack?: () => mixed, title: string}) => (
  <View style={styles.headerContainer}>
    <View style={styles.header}>
      <View style={styles.headerCenter}>
        <Text style={styles.title}>{title}</Text>
      </View>
      {onBack && (
        <View style={styles.headerLeft}>
          <Button title="Back" onPress={onBack} />
        </View>
      )}
    </View>
  </View>
);

class RNTesterApp extends React.Component<Props, RNTesterNavigationState> {
  _mounted: boolean;

  constructor(props: Props) {
    super(props);
    const exampleAction = URIActionMap(this.props.exampleFromAppetizeParams);
    const initialAction = exampleAction || {type: 'InitialAction'};
    this.state = RNTesterNavigationReducer(undefined, initialAction);
  }

  componentDidMount() {
    this._mounted = true;

    Linking.getInitialURL().then((url) => {
      if (!this._mounted) {
        return;
      }

      const urlAction = URIActionMap(url);
      if (urlAction) {
        this._handleAction(urlAction);
      }
    });

    Linking.addEventListener('url', this._handleOpenURL);
    BackHandler.addEventListener('hardwareBackPress', this._handleBack);
  }

  componentWillUnmount() {
    this._mounted = false;
    // Linking.removeEventListener('url', this._handleOpenURL);
    // BackHandler.removeEventListener('hardwareBackPress', this._handleBack);
  }

  _handleOpenURL = (event: {url: string}) => {
    const action = URIActionMap(event.url);
    this._handleAction(action);
  };

  _handleBack = () => {
    this._handleAction(RNTesterActions.Back());
    return true;
  };

  _handleAction = (action: ?RNTesterAction) => {
    if (!action) {
      return;
    }

    const newState = RNTesterNavigationReducer(this.state, action);

    if (this.state !== newState) {
      this.setState(newState);
    }
  };

  render(): React.Node | null {
    if (!this.state) {
      return null;
    }

    if (this.state.openExample) {
      const Component = RNTesterList.Modules[this.state.openExample];
      if (Component && Component.external) {
        return <Component onExampleExit={this._handleBack} />;
      } else {
        return (
          <View style={styles.exampleContainer}>
            <Header onBack={this._handleBack} title={Component.title} />
            <RNTesterExampleContainer module={Component} />
          </View>
        );
      }
    }

    return (
      <View style={styles.exampleContainer}>
        <Header title="RNTester" />
        <RNTesterExampleList
          onNavigate={this._handleAction}
          list={RNTesterList}
        />
      </View>
    );
  }
}

const styles = StyleSheet.create({
  headerContainer: {
    borderBottomWidth: StyleSheet.hairlineWidth,
    borderBottomColor: '#96969A',
    backgroundColor: '#F5F5F6',
  },
  header: {
    height: 40,
    flexDirection: 'row',
  },
  headerLeft: {},
  headerCenter: {
    flex: 1,
    position: 'absolute',
    top: 7,
    left: 0,
    right: 0,
    alignItems: 'center',
  },
  title: {
    fontSize: 19,
    fontWeight: '600',
    textAlign: 'center',
  },
  exampleContainer: {
    width: '100%',
    height: '100%',
    paddingTop: StatusBar.currentHeight || 0,
  },
});

// Register suitable examples for snapshot tests
RNTesterList.ComponentExamples.concat(RNTesterList.APIExamples).forEach(
  (Example: RNTesterExample) => {
    const ExampleModule = Example.module;
    if (ExampleModule.displayName) {
      class Snapshotter extends React.Component<{}> {
        render() {
          return (
            <SnapshotViewIOS>
              <RNTesterExampleContainer module={ExampleModule} />
            </SnapshotViewIOS>
          );
        }
      }
      AppRegistry.registerComponent(
        ExampleModule.displayName,
        () => Snapshotter,
      );
    }
  },
);

module.exports = RNTesterApp;
