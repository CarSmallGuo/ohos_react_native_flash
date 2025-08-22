// App.tsx or App.jsx
import React, {useRef, useEffect, useState} from 'react';
import {View, TextInput, StyleSheet, Text} from 'react-native';

// ⚠️ Internal React Native module -- use with caution!
import DocumentSelectionState from 'react-native/Libraries/vendor/document/selection/DocumentSelectionState';

export default function App() {
  // Create the selection state ref (this remains immutable)
  const selectionState = useRef(new DocumentSelectionState(0, 0)).current;

  // Keep track of selection in component state (this is controlled)
  const [selection, setSelection] = useState({start: 0, end: 0});

  // Optional: controlled input value
  const [text, setText] = useState('Try selecting or moving the cursor...');

  useEffect(() => {
    const subUpdate = selectionState.addListener('update', () => {
      const start = selectionState.getStartOffset();
      const end = selectionState.getEndOffset();
    });

    const subFocus = selectionState.addListener('focus', () => {
      console.log('[SelectionState] Focused');
    });

    const subBlur = selectionState.addListener('blur', () => {
      console.log('[SelectionState] Blurred');
    });

    return () => {
      subUpdate.remove();
      subFocus.remove();
      subBlur.remove();
    };
  }, [selectionState]);

  return (
    <View style={styles.container}>
      <Text style={styles.title}>React Native selectionState Demo</Text>

      <TextInput
        style={styles.input}
        value={text}
        onChangeText={setText}
        multiline
        selection={selection} // ✅ controls the cursor position
        selectionState={selectionState} // ✅ keeps internal DocumentSelectionState in sync
      />

      <Text style={styles.label}>Selection Start: {selection.start}</Text>
      <Text style={styles.label}>Selection End: {selection.end}</Text>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    paddingTop: 60,
    paddingHorizontal: 20,
  },
  title: {
    fontSize: 20,
    marginBottom: 20,
    fontWeight: '600',
    textAlign: 'center',
  },
  input: {
    height: 120,
    borderWidth: 1,
    borderColor: '#aaa',
    padding: 12,
    fontSize: 16,
    textAlignVertical: 'top', // For Android multiline alignment
    borderRadius: 6,
  },
  label: {
    marginTop: 12,
    fontSize: 16,
  },
});
