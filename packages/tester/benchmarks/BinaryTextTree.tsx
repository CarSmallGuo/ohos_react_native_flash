/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
import React, {useState} from 'react';
import {View, Text, Button, StyleSheet, ScrollView} from 'react-native';

export function BinaryTextTree() {
  const [depth, setDepth] = useState(0);

  const renderBinaryTree = (currentDepth, nodeIndex) => {
    if (currentDepth > depth) return null;

    const isLeaf = currentDepth === depth;

    if (isLeaf) {
      return <Text key={`leaf-${nodeIndex}`}>Text #{nodeIndex}</Text>;
    }

    return (
      <View key={`node-${currentDepth}-${nodeIndex}`} style={styles.node}>
        {renderBinaryTree(currentDepth + 1, nodeIndex * 2)}
        {renderBinaryTree(currentDepth + 1, nodeIndex * 2 + 1)}
      </View>
    );
  };

  const handleDepthSelect = selectedDepth => {
    setDepth(selectedDepth);
  };

  return (
    <View style={styles.container}>
      <Text style={styles.info}>depth: {depth}</Text>

      <View style={styles.buttonContainer}>
        {[...Array(12).keys()].map(num => (
          <Button
            key={`btn-${num}`}
            title={`${num + 1}`}
            onPress={() => handleDepthSelect(num + 1)}
            color="#4E9AF1"
          />
        ))}
      </View>

      <ScrollView contentContainerStyle={styles.treeContainer}>
        {depth > 0 ? renderBinaryTree(1, 0) : null}
      </ScrollView>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    padding: 20,
    backgroundColor: '#f5f5f5',
  },
  header: {
    fontSize: 24,
    fontWeight: 'bold',
    textAlign: 'center',
    marginBottom: 10,
    color: '#333',
  },
  info: {
    textAlign: 'center',
    marginBottom: 20,
    color: '#666',
  },
  buttonContainer: {
    flexDirection: 'row',
    flexWrap: 'wrap',
    justifyContent: 'center',
    gap: 10,
    marginBottom: 20,
  },
  treeContainer: {
    alignItems: 'center',
    paddingVertical: 20,
  },
  node: {
    alignItems: 'center',
    justifyContent: 'center',
  },
});
