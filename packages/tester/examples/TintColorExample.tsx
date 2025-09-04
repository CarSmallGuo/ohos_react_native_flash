import {Image, ScrollView, Text, StyleSheet, View} from 'react-native';

export function TintColorExample() {
  return (
    <ScrollView style={{flex: 1}}>
      <View style={{flexDirection: 'column'}}>
        <Text style={{color: 'white'}}>
          This example tests some configurations of using the tintColor prop of
          the Image component. The colors should be consistent with Android.
        </Text>
        <View style={styles.gallery}>
          <Image source={require('../assets/test.png')} style={styles.image} />
          <Image
            source={require('../assets/test.png')}
            style={styles.image}
            tintColor="rgb(241, 35, 70)"
          />
          <Image
            source={require('../assets/test.png')}
            style={{tintColor: 'rgb(241, 35, 70)', ...styles.image}}
          />
          <Image
            source={require('../assets/test.png')}
            style={{opacity: 0.7, ...styles.image}}
          />
          <Image
            source={require('../assets/test.png')}
            style={{opacity: 0.7, ...styles.image}}
            tintColor="rgb(241, 35, 70)"
          />
          <Image
            source={require('../assets/test.png')}
            style={{
              opacity: 0.7,
              tintColor: 'rgb(241, 35, 70)',
              ...styles.image,
            }}
          />
          <Image
            source={require('../assets/test.png')}
            style={{...styles.image}}
          />
          <Image
            source={require('../assets/test.png')}
            style={styles.image}
            tintColor="rgba(241, 35, 70, 0.7)"
          />
          <Image
            source={require('../assets/test.png')}
            style={{
              tintColor: 'rgba(241, 35, 70, 0.7)',
              ...styles.image,
            }}
          />
        </View>
      </View>
    </ScrollView>
  );
}

const styles = StyleSheet.create({
  image: {
    width: '31%',
    aspectRatio: 1,
  },
  gallery: {
    backgroundColor: 'grey',
    width: '100%',
    flexWrap: 'wrap',
    flexDirection: 'row',
    gap: 11,
  },
});
