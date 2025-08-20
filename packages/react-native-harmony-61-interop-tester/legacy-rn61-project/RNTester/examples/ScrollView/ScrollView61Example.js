const React = require('react');
const {
  ScrollView,
  StyleSheet,
  Text,
  TouchableOpacity,
  View,
} = require('react-native');
const createReactClass = require('create-react-class');
const MyScrollResponderMixin = {
  onScrollBeginDrag() {
    console.log('Scroll is beginning to drag');
  },
  onScrollEndDrag() {
    console.log('Finished dragging');
  },
};

const MyScrollComponent = createReactClass({
  mixins: [MyScrollResponderMixin],
  getInitialState() {
    return { scrollViewRef: null };
  },
  handleScrollToTop() {
    if (this.scrollViewRef) {
      console.log('Scrolling to top');
      this.scrollViewRef.scrollWithoutAnimationTo(0, 0);
    }
  },
  handleScrollToEnd() {
    if (this.scrollViewRef) {
      console.log('Scrolling to end');
      this.scrollViewRef.scrollToEnd({animated: true});
    }
  },
  setScrollViewRef(ref) {
    if (!this.scrollViewRef && ref) {
      this.scrollViewRef = ref;
    }
  },
  render() {
    return (
      <View style={styles.container}>
        <ScrollView
          ref={this.setScrollViewRef}
          style={styles.scrollView}
          scrollEnabled={true}
          onScrollEndDrag={this.onScrollEndDrag}
          onScrollBeginDrag={this.onScrollBeginDrag}
        >
          {new Array(12).fill().map((_, i) => (
            <View key={i} style={styles.box}>
              <Text>Item {i + 1}</Text>
            </View>
          ))}
        </ScrollView>
        <View style={styles.buttons}>
          <TouchableOpacity style={styles.button} onPress={this.handleScrollToTop}>
            <Text>Scroll to Top</Text>
          </TouchableOpacity>
          <TouchableOpacity style={styles.button} onPress={this.handleScrollToEnd}>
            <Text>Scroll to Bottom</Text>
          </TouchableOpacity>
        </View>
      </View>
    );
  }
});

const styles = StyleSheet.create({
  container: {
    flex: 1,
    marginTop: 20
  },
  scrollView: {
    backgroundColor: 'lightgrey',
    flex: 1,
    margin: 10,
  },
  box: {
    backgroundColor: 'skyblue',
    margin: 10,
    height: 100,
    justifyContent: 'center',
    alignItems: 'center',
  },
  buttons: {
    flexDirection: 'row',
    justifyContent: 'space-around',
    marginVertical: 20,
  },
  button: {
    backgroundColor: '#cccccc',
    padding: 10,
    borderRadius: 5,
  },
});

exports.title = '<ScrollView61>';
exports.description = 'Component that shows back-ported ScrollView functionalities.';
exports.examples = [
  {
    title: 'Scroll view 61',
    render: function(): React.Element<typeof MyScrollComponent> {
      return <MyScrollComponent />;
    },
  },
];