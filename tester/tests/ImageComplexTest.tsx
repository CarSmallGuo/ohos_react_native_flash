import React, { useState, useEffect } from 'react';
import {
  View,
  Text,
  FlatList,
  Image,
  TouchableOpacity,
  Modal,
  StyleSheet,
  ActivityIndicator,
  Alert,
} from 'react-native';
import { GestureHandlerRootView } from 'react-native-gesture-handler';
import { PinchGestureHandler, State } from 'react-native-gesture-handler';

const ImageComplexTest = () => {
  const [images, setImages] = useState([]);
  const [loading, setLoading] = useState(true);
  const [selectedImage, setSelectedImage] = useState(null);
  const [scale, setScale] = useState(1);

  // Fetch image list from an API
  useEffect(() => {
    fetchImages();
  }, []);

  const fetchImages = async () => {
    try {
      const response = await fetch('https://jsonplaceholder.typicode.com/photos?_limit=20');
      const data = await response.json();
      setImages(data);
      setLoading(false);
    } catch (error) {
      Alert.alert('Error', 'Failed to load images.');
      setLoading(false);
    }
  };

  const handlePinchGesture = (event) => {
    if (event.nativeEvent.state === State.ACTIVE) {
      setScale(event.nativeEvent.scale);
    }
  };

  const renderImage = ({ item }) => (
    <TouchableOpacity onPress={() => setSelectedImage(item.url)}>
      <Image
        source={{ uri: item.thumbnailUrl }}
        style={styles.image}
        onError={(e) => console.log('Error loading image:', e.nativeEvent.error)}
        loadingIndicatorSource={<ActivityIndicator size="small" color="#0000ff" />}
      />
    </TouchableOpacity>
  );

  if (loading) {
    return (
      <View style={styles.loadingContainer}>
        <ActivityIndicator size="large" color="#007AFF" />
        <Text>Loading Images...</Text>
      </View>
    );
  }

  return (
    <GestureHandlerRootView style={{ flex: 1 }}>
      <View style={styles.container}>
        <FlatList
          data={images}
          keyExtractor={(item) => item.id.toString()}
          renderItem={renderImage}
          numColumns={3}
          contentContainerStyle={styles.listContainer}
        />

        {/* Modal for full-screen image view */}
        <Modal
          visible={!!selectedImage}
          transparent={true}
          animationType="fade"
          onRequestClose={() => setSelectedImage(null)}
        >
          <View style={styles.modalContainer}>
            <PinchGestureHandler onGestureEvent={handlePinchGesture}>
              <Image
                source={{ uri: selectedImage }}
                style={[styles.fullScreenImage, { transform: [{ scale }] }]}
                resizeMode="contain"
              />
            </PinchGestureHandler>
            <TouchableOpacity
              style={styles.closeButton}
              onPress={() => {
                setSelectedImage(null);
                setScale(1);
              }}
            >
              <Text style={styles.closeButtonText}>Close</Text>
            </TouchableOpacity>
          </View>
        </Modal>
      </View>
    </GestureHandlerRootView>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: '#f0f0f0',
  },
  listContainer: {
    padding: 10,
  },
  image: {
    width: 100,
    height: 100,
    margin: 5,
    borderRadius: 10,
    backgroundColor: '#ccc',
  },
  loadingContainer: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
  },
  modalContainer: {
    flex: 1,
    backgroundColor: 'rgba(0, 0, 0, 0.9)',
    justifyContent: 'center',
    alignItems: 'center',
  },
  fullScreenImage: {
    width: '100%',
    height: '80%',
  },
  closeButton: {
    position: 'absolute',
    bottom: 30,
    alignSelf: 'center',
    backgroundColor: '#fff',
    paddingHorizontal: 20,
    paddingVertical: 10,
    borderRadius: 20,
  },
  closeButtonText: {
    color: '#007AFF',
    fontSize: 16,
  },
});

export default ImageComplexTest;
