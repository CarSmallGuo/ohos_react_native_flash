import React, { useState, useEffect } from 'react';
import {
  View,
  Text,
  StyleSheet,
  ScrollView,
  TouchableOpacity,
  Alert,
} from 'react-native';
import { AsyncStorage } from 'react-native';

const AsyncStorageDemo = () => {
  console.log("chy AsyncStorageDemo rendered");
  const [keys, setKeys] = useState([]);
  const [storageData, setStorageData] = useState({});
  const [loading, setLoading] = useState(false);
  const [selectedKeys, setSelectedKeys] = useState([]); // 用于批量操作的选择状态

  // 获取所有键并获取对应的值
  const fetchAllKeysAndData = async () => {
    setLoading(true);
    try {
      // 获取所有键
      const allKeys = await AsyncStorage.getAllKeys();
      console.log('所有键:', allKeys);
      setKeys(allKeys);

      // 使用 multiGet 一次性获取所有键值对
      const keyValuePairs = await AsyncStorage.multiGet(allKeys);
      console.log('键值对:', keyValuePairs);

      // 转换为对象形式便于显示
      const dataObject = {};
      keyValuePairs.forEach(([key, value]) => {
        dataObject[key] = value;
      });
      setStorageData(dataObject);
    } catch (error) {
      console.error('获取数据时发生错误:', error);
      Alert.alert('错误', '获取存储数据时发生错误');
    } finally {
      setLoading(false);
    }
  };

  // 添加测试数据
  const addTestData = async () => {
    try {
      const testData = {
        'user_name': '张三',
        'user_age': '25',
        'app_theme': 'dark',
        'app_language': 'zh-CN',
        'last_login': new Date().toISOString(),
        'user_email': 'zhangsan@example.com',
        'user_preferences': JSON.stringify({ notifications: true, theme: 'dark' }),
        'app_version': '1.0.0',
        'session_count': '15',
        'favorite_categories': JSON.stringify(['tech', 'sports', 'music'])
      };

      // 使用 multiSet 批量设置数据
      const pairs = Object.entries(testData).map(([key, value]) => [key, value]);
      console.log('添加测试数据:', pairs);
      await AsyncStorage.multiSet(pairs);
      
      Alert.alert('成功', '测试数据已添加');
      fetchAllKeysAndData(); // 重新加载数据
    } catch (error) {
      console.error('添加测试数据时发生错误:', error);
      Alert.alert('错误', '添加测试数据时发生错误');
    }
  };

  // 清空所有数据
  const clearAllData = async () => {
    try {
      await AsyncStorage.clear();
      Alert.alert('成功', '所有数据已清空');
      setKeys([]);
      setStorageData({});
      setSelectedKeys([]);
    } catch (error) {
      console.error('清空数据时发生错误:', error);
      Alert.alert('错误', '清空数据时发生错误');
    }
  };

  // 删除特定键
  const removeItem = async (keyToRemove) => {
    try {
      await AsyncStorage.removeItem(keyToRemove);
      Alert.alert('成功', `已删除: ${keyToRemove}`);
      fetchAllKeysAndData(); // 重新加载数据
    } catch (error) {
      console.error('删除数据时发生错误:', error);
      Alert.alert('错误', '删除数据时发生错误');
    }
  };

  // 获取特定键的值
  const getItem = async (key) => {
    try {
      const value = await AsyncStorage.getItem(key);
      Alert.alert(`键: ${key}`, `值: ${value}`);
      return value;
    } catch (error) {
      console.error('获取数据时发生错误:', error);
      Alert.alert('错误', '获取数据时发生错误');
    }
  };

  // multiGet 用例：批量获取特定键的值
  const batchGetItems = async () => {
    if (selectedKeys.length === 0) {
      Alert.alert('提示', '请先选择要获取的键');
      return;
    }

    try {
      const keyValuePairs = await AsyncStorage.multiGet(selectedKeys);
      console.log('批量获取的键值对:', keyValuePairs);
      
      let message = '批量获取结果:\n\n';
      keyValuePairs.forEach(([key, value]) => {
        message += `${key}: ${value}\n`;
      });
      
      Alert.alert('批量获取结果', message);
    } catch (error) {
      console.error('批量获取数据时发生错误:', error);
      Alert.alert('错误', '批量获取数据时发生错误');
    }
  };

  // multiRemove 用例：批量删除选中的键
  const batchRemoveItems = async () => {
    if (selectedKeys.length === 0) {
      Alert.alert('提示', '请先选择要删除的键');
      return;
    }

    try {
      await AsyncStorage.multiRemove(selectedKeys);
      Alert.alert('成功', `已批量删除 ${selectedKeys.length} 个键`);
      setSelectedKeys([]);
      fetchAllKeysAndData(); // 重新加载数据
    } catch (error) {
      console.error('批量删除数据时发生错误:', error);
      Alert.alert('错误', '批量删除数据时发生错误');
    }
  };

  // 选择/取消选择键
  const toggleKeySelection = (key) => {
    setSelectedKeys(prev => {
      if (prev.includes(key)) {
        return prev.filter(k => k !== key);
      } else {
        return [...prev, key];
      }
    });
  };

  // 选择所有键
  const selectAllKeys = () => {
    setSelectedKeys(keys);
  };

  // 清除所有选择
  const clearSelection = () => {
    setSelectedKeys([]);
  };

  // 组件挂载时加载数据
  useEffect(() => {
    fetchAllKeysAndData();
  }, []);

  return (
    <View style={styles.container}>
      <Text style={styles.title}>AsyncStorage.getAllKeys() 示例</Text>
      
      {/* 控制按钮 */}
      <View style={styles.buttonContainer}>
        <TouchableOpacity 
          style={[styles.button, styles.testButton]} 
          onPress={addTestData}
          disabled={loading}
        >
          <Text style={styles.buttonText}>添加测试数据</Text>
        </TouchableOpacity>
        
        <TouchableOpacity 
          style={[styles.button, styles.refreshButton]} 
          onPress={fetchAllKeysAndData}
          disabled={loading}
        >
          <Text style={styles.buttonText}>
            {loading ? '加载中...' : '刷新数据'}
          </Text>
        </TouchableOpacity>
        
        <TouchableOpacity 
          style={[styles.button, styles.clearButton]} 
          onPress={clearAllData}
          disabled={loading}
        >
          <Text style={styles.buttonText}>清空所有数据</Text>
        </TouchableOpacity>
      </View>

      {/* 批量操作按钮 */}
      <View style={styles.batchButtonContainer}>
        <Text style={styles.batchTitle}>
          批量操作 (已选择: {selectedKeys.length})
        </Text>
        <View style={styles.batchActions}>
          <TouchableOpacity 
            style={[styles.batchButton, styles.selectButton]} 
            onPress={selectAllKeys}
          >
            <Text style={styles.batchButtonText}>全选</Text>
          </TouchableOpacity>
          
          <TouchableOpacity 
            style={[styles.batchButton, styles.clearSelectButton]} 
            onPress={clearSelection}
          >
            <Text style={styles.batchButtonText}>清空选择</Text>
          </TouchableOpacity>
          
          <TouchableOpacity 
            style={[styles.batchButton, styles.multiGetButton]} 
            onPress={batchGetItems}
            disabled={selectedKeys.length === 0}
          >
            <Text style={styles.batchButtonText}>批量获取</Text>
          </TouchableOpacity>
          
          <TouchableOpacity 
            style={[styles.batchButton, styles.multiRemoveButton]} 
            onPress={batchRemoveItems}
            disabled={selectedKeys.length === 0}
          >
            <Text style={styles.batchButtonText}>批量删除</Text>
          </TouchableOpacity>
        </View>
      </View>

      {/* 数据显示 */}
      <ScrollView style={styles.dataContainer}>
        <View style={styles.section}>
          <Text style={styles.sectionTitle}>
            存储的键 ({keys.length} 个)
          </Text>
          {keys.length === 0 ? (
            <Text style={styles.emptyText}>暂无存储数据</Text>
          ) : (
            keys.map((key, index) => (
              <View 
                key={key} 
                style={[
                  styles.itemContainer,
                  selectedKeys.includes(key) && styles.selectedItem
                ]}
              >
                <View style={styles.itemHeader}>
                  <TouchableOpacity 
                    style={styles.keySelection} 
                    onPress={() => toggleKeySelection(key)}
                  >
                    <View style={[
                      styles.checkbox,
                      selectedKeys.includes(key) && styles.checkboxSelected
                    ]}>
                      {selectedKeys.includes(key) && <Text style={styles.checkmark}>✓</Text>}
                    </View>
                    <Text style={styles.keyText}>
                      {index + 1}. {key}
                    </Text>
                  </TouchableOpacity>
                  
                  <View style={styles.itemActions}>
                    <TouchableOpacity 
                      onPress={() => getItem(key)}
                      style={styles.actionButton}
                    >
                      <Text style={styles.actionButtonText}>查看</Text>
                    </TouchableOpacity>
                    <TouchableOpacity 
                      onPress={() => removeItem(key)}
                      style={[styles.actionButton, styles.deleteButton]}
                    >
                      <Text style={styles.actionButtonText}>删除</Text>
                    </TouchableOpacity>
                  </View>
                </View>
                <Text style={styles.valueText}>
                  值: {storageData[key] || '(空)'}
                </Text>
              </View>
            ))
          )}
        </View>

        {/* 原始数据预览 */}
        <View style={styles.section}>
          <Text style={styles.sectionTitle}>原始数据预览</Text>
          <Text style={styles.jsonText}>
            {JSON.stringify(storageData, null, 2)}
          </Text>
        </View>
      </ScrollView>
    </View>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: '#f5f5f5',
    paddingTop: 50,
    paddingHorizontal: 16,
  },
  title: {
    fontSize: 20,
    fontWeight: 'bold',
    textAlign: 'center',
    marginBottom: 20,
    color: '#333',
  },
  buttonContainer: {
    flexDirection: 'row',
    justifyContent: 'space-between',
    marginBottom: 20,
  },
  button: {
    flex: 1,
    paddingVertical: 12,
    borderRadius: 8,
    alignItems: 'center',
    marginHorizontal: 4,
  },
  testButton: {
    backgroundColor: '#4CAF50',
  },
  refreshButton: {
    backgroundColor: '#2196F3',
  },
  clearButton: {
    backgroundColor: '#F44336',
  },
  buttonText: {
    color: 'white',
    fontWeight: 'bold',
  },
  batchButtonContainer: {
    backgroundColor: 'white',
    borderRadius: 8,
    padding: 16,
    marginBottom: 20,
  },
  batchTitle: {
    fontSize: 16,
    fontWeight: 'bold',
    marginBottom: 10,
    color: '#333',
  },
  batchActions: {
    flexDirection: 'row',
    justifyContent: 'space-between',
  },
  batchButton: {
    flex: 1,
    paddingVertical: 8,
    borderRadius: 6,
    alignItems: 'center',
    marginHorizontal: 4,
  },
  selectButton: {
    backgroundColor: '#FF9800',
  },
  clearSelectButton: {
    backgroundColor: '#795548',
  },
  multiGetButton: {
    backgroundColor: '#2196F3',
  },
  multiRemoveButton: {
    backgroundColor: '#F44336',
  },
  batchButtonText: {
    color: 'white',
    fontWeight: 'bold',
    fontSize: 12,
  },
  dataContainer: {
    flex: 1,
    backgroundColor: 'white',
    borderRadius: 8,
    padding: 16,
  },
  section: {
    marginBottom: 20,
  },
  sectionTitle: {
    fontSize: 18,
    fontWeight: 'bold',
    marginBottom: 10,
    color: '#333',
  },
  emptyText: {
    textAlign: 'center',
    color: '#999',
    fontStyle: 'italic',
    marginVertical: 20,
  },
  itemContainer: {
    backgroundColor: '#f9f9f9',
    padding: 12,
    borderRadius: 6,
    marginBottom: 8,
    borderWidth: 1,
    borderColor: '#eee',
  },
  selectedItem: {
    backgroundColor: '#e3f2fd',
    borderColor: '#2196F3',
  },
  itemHeader: {
    flexDirection: 'row',
    justifyContent: 'space-between',
    alignItems: 'center',
    marginBottom: 6,
  },
  keySelection: {
    flexDirection: 'row',
    alignItems: 'center',
    flex: 1,
  },
  checkbox: {
    width: 20,
    height: 20,
    borderRadius: 4,
    borderWidth: 2,
    borderColor: '#ccc',
    marginRight: 8,
    justifyContent: 'center',
    alignItems: 'center',
  },
  checkboxSelected: {
    backgroundColor: '#2196F3',
    borderColor: '#2196F3',
  },
  checkmark: {
    color: 'white',
    fontWeight: 'bold',
    fontSize: 12,
  },
  keyText: {
    fontWeight: 'bold',
    color: '#333',
    fontSize: 16,
  },
  itemActions: {
    flexDirection: 'row',
  },
  actionButton: {
    backgroundColor: '#607D8B',
    paddingHorizontal: 8,
    paddingVertical: 4,
    borderRadius: 4,
    marginLeft: 6,
  },
  deleteButton: {
    backgroundColor: '#FF5722',
  },
  actionButtonText: {
    color: 'white',
    fontSize: 12,
    fontWeight: 'bold',
  },
  valueText: {
    color: '#666',
    fontSize: 14,
    marginTop: 4,
  },
  jsonText: {
    backgroundColor: '#f5f5f5',
    padding: 10,
    borderRadius: 6,
    fontFamily: 'monospace',
    fontSize: 12,
  },
});

exports.title = 'AsyncStorage';
exports.description = 'Asynchronous local disk storage.';
exports.examples = [
  {
    title: 'Basics - getItem, setItem, removeItem',
    render(): React.Element<any> {
      return <AsyncStorageDemo />;
    },
  },
];
