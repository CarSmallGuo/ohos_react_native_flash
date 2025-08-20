<<<<<<< HEAD
=======
const React = require('react');
>>>>>>> 5f209c176 (Add draft of scroll view back-port)
const {
  ScrollView,
  StyleSheet,
  Text,
  TouchableOpacity,
  View,
} = require('react-native');
<<<<<<< HEAD

const Item = (props) => {
  return (
    <View style={styles.item}>
      <Text>{props.msg}</Text>
    </View>
  );
};

const createItemRow = (msg, index) => <Item key={index} msg={msg} />;

const MyScrollViewComponent = () => {
  let _scrollView;

  const ITEMS = [...Array(12)].map((_, i) => `Item ${i}`);

  return (
    <View>
      <ScrollView
        ref={(scrollView) => {
          _scrollView = scrollView;
        }}
        automaticallyAdjustContentInsets={false}
        onScroll={() => {
          console.log('onScroll!');
        }}
        scrollEventThrottle={200}
        style={styles.scrollView}
      >
        {ITEMS.map(createItemRow)}
      </ScrollView>
      <TouchableOpacity style={styles.button} onPress={() => _scrollView.scrollWithoutAnimationTo(0, 0)}>
        <Text>Scroll to top</Text>
      </TouchableOpacity>
      <TouchableOpacity style={styles.button} onPress={() => _scrollView.scrollToEnd({ animated: true })}>
        <Text>Scroll to bottom</Text>
      </TouchableOpacity>
    </View>
  );
};

const styles = StyleSheet.create({
  scrollView: {
    backgroundColor: '#eeeeee',
    height: 300,
  },
  button: {
    margin: 5,
    padding: 5,
    alignItems: 'center',
    backgroundColor: '#cccccc',
    borderRadius: 3,
  },
  item: {
    margin: 5,
    padding: 5,
    backgroundColor: '#cccccc',
    borderRadius: 3,
    minWidth: 96,
  },
});

exports.displayName = 'ScrollViewExample61';
exports.title = '<ScrollView61>';
exports.description = "A simple example of a ScrollView component with buttons to scroll to the top and bottom.";
exports.examples = [
  {
    title: 'Default ScrollView Example',
    description: 'This example demonstrates a simple scrollable view with buttons to scroll to the top and bottom of the content.',
    render: function() {
      return <MyScrollViewComponent />;
=======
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
>>>>>>> 5f209c176 (Add draft of scroll view back-port)
    },
  },
];