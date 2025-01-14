import React, { Component } from 'react';
import {
  View,
  StyleSheet,
  Image,
} from 'react-native';

interface ImageCellProps {
  thumbnails: string;
  height: number;
  width: number;
}

class ImageCell extends Component<ImageCellProps> {
  render() {
    const {
      thumbnails,
      height,
      width
    } = this.props;
    return (
      <View style={styles.itemContainer}>
        <Image
          source={{ uri: thumbnails }}
          style={{ width: width, height: height }}
          resizeMode='cover'
        />
      </View>
    );
  }
}

const styles = StyleSheet.create({
  itemContainer: {
    flex: 1,
    borderTopLeftRadius: 16,
    borderTopRightRadius: 16,
    flexDirection: 'column',
    overflow: 'hidden',
  },
});

export default ImageCell;
