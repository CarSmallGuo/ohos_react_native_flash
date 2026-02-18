import React, {useRef, useState} from 'react';
import {
  View,
  Text,
  StyleSheet,
  Animated,
  TouchableOpacity,
  ScrollView,
} from 'react-native';

/** 第二个按钮跳转的详情页面 */
function DetailPage({onBack}: {onBack: () => void}) {
  return (
    <ScrollView style={detailStyles.container}>
      {/* 顶部返回栏 */}
      <TouchableOpacity style={detailStyles.backBtn} onPress={onBack}>
        <Text style={detailStyles.backText}>← 返回</Text>
      </TouchableOpacity>

      {/* 头部横幅 */}
      <View style={detailStyles.banner}>
        <Text style={detailStyles.bannerText}>详情页面</Text>
      </View>

      {/* 信息卡片区域 */}
      <View style={detailStyles.card}>
        <View style={detailStyles.cardHeader}>
          <View style={detailStyles.avatar} />
          <View style={detailStyles.cardHeaderText}>
            <View style={detailStyles.titleBar} />
            <View style={detailStyles.subtitleBar} />
          </View>
        </View>
        <View style={detailStyles.cardBody}>
          <View style={detailStyles.textLine} />
          <View style={[detailStyles.textLine, {width: '80%'}]} />
          <View style={[detailStyles.textLine, {width: '60%'}]} />
        </View>
      </View>

      {/* 网格布局 */}
      <View style={detailStyles.grid}>
        {['#FF6B6B', '#4ECDC4', '#45B7D1', '#96CEB4', '#FFEAA7', '#DDA0DD'].map(
          (color, index) => (
            <View key={index} style={[detailStyles.gridItem, {backgroundColor: color}]}>
              <Text style={detailStyles.gridText}>{index + 1}</Text>
            </View>
          ),
        )}
      </View>

      {/* 底部横条 */}
      <View style={detailStyles.footer}>
        <View style={detailStyles.footerLine} />
        <View style={[detailStyles.footerLine, {width: '50%'}]} />
      </View>
    </ScrollView>
  );
}

const detailStyles = StyleSheet.create({
  container: {flex: 1, backgroundColor: '#F5F5F5'},
  backBtn: {
    paddingHorizontal: 20,
    paddingVertical: 14,
    backgroundColor: '#fff',
  },
  backText: {fontSize: 16, color: '#333'},
  banner: {
    height: 160,
    backgroundColor: '#6C5CE7',
    justifyContent: 'center',
    alignItems: 'center',
    marginBottom: 16,
  },
  bannerText: {fontSize: 28, fontWeight: 'bold', color: '#fff'},
  card: {
    backgroundColor: '#fff',
    marginHorizontal: 16,
    borderRadius: 12,
    padding: 16,
    marginBottom: 16,
  },
  cardHeader: {flexDirection: 'row', alignItems: 'center', marginBottom: 16},
  avatar: {
    width: 48,
    height: 48,
    borderRadius: 24,
    backgroundColor: '#A29BFE',
  },
  cardHeaderText: {marginLeft: 12, flex: 1},
  titleBar: {
    height: 14,
    width: '70%',
    backgroundColor: '#DDD',
    borderRadius: 4,
    marginBottom: 8,
  },
  subtitleBar: {
    height: 10,
    width: '50%',
    backgroundColor: '#EEE',
    borderRadius: 4,
  },
  cardBody: {},
  textLine: {
    height: 10,
    width: '100%',
    backgroundColor: '#EEE',
    borderRadius: 4,
    marginBottom: 8,
  },
  grid: {
    flexDirection: 'row',
    flexWrap: 'wrap',
    paddingHorizontal: 12,
    marginBottom: 16,
  },
  gridItem: {
    width: '30%',
    aspectRatio: 1,
    margin: '1.5%',
    borderRadius: 12,
    justifyContent: 'center',
    alignItems: 'center',
  },
  gridText: {fontSize: 20, fontWeight: 'bold', color: '#fff'},
  footer: {
    backgroundColor: '#fff',
    marginHorizontal: 16,
    borderRadius: 12,
    padding: 20,
    alignItems: 'center',
    marginBottom: 40,
  },
  footerLine: {
    height: 10,
    width: '80%',
    backgroundColor: '#EEE',
    borderRadius: 4,
    marginBottom: 10,
  },
});

/** 主页面：包含 3 个按钮 */
function App() {
  const [currentPage, setCurrentPage] = useState<'home' | 'detail'>('home');
  const scaleAnim = useRef(new Animated.Value(1)).current;

  const handleFirstButtonPress = () => {
    console.log('[BlueBtn] onPress triggered');
    // 按下时缩小再弹回，提供动画反馈
    Animated.sequence([
      Animated.timing(scaleAnim, {
        toValue: 0.7,
        duration: 120,
        useNativeDriver: false,
      }),
      Animated.spring(scaleAnim, {
        toValue: 1,
        friction: 3,
        tension: 100,
        useNativeDriver: false,
      }),
    ]).start();
  };

  if (currentPage === 'detail') {
    return <DetailPage onBack={() => setCurrentPage('home')} />;
  }

  return (
    <View style={styles.container}>
      <Text style={styles.title}>三按钮演示</Text>

      <View style={styles.buttonRow}>
        {/* 按钮1：蓝色，无文字，点击有缩放动画反馈 */}
        <TouchableOpacity activeOpacity={0.8} onPress={handleFirstButtonPress}>
          <Animated.View
            collapsable={false}
            style={[
              styles.btn,
              styles.btn1,
              {transform: [{scale: scaleAnim}]},
            ]}
          />
        </TouchableOpacity>

        {/* 按钮2：绿色，无文字，点击跳转详情页 */}
        <TouchableOpacity
          activeOpacity={0.8}
          onPress={() => setCurrentPage('detail')}>
          <View style={[styles.btn, styles.btn2]} />
        </TouchableOpacity>

        {/* 按钮3：橙色，有文字 */}
        <TouchableOpacity activeOpacity={0.8}>
          <View style={[styles.btn, styles.btn3]}>
            <Text style={styles.btnText}>点击</Text>
          </View>
        </TouchableOpacity>
      </View>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: '#F8F9FA',
    justifyContent: 'center',
    alignItems: 'center',
  },
  title: {
    fontSize: 22,
    fontWeight: 'bold',
    color: '#333',
    marginBottom: 40,
  },
  buttonRow: {
    flexDirection: 'row',
    justifyContent: 'center',
    alignItems: 'center',
    gap: 24,
  },
  btn: {
    width: 80,
    height: 80,
    borderRadius: 16,
    justifyContent: 'center',
    alignItems: 'center',
  },
  btn1: {
    backgroundColor: '#3498DB',
  },
  btn2: {
    backgroundColor: '#2ECC71',
  },
  btn3: {
    backgroundColor: '#F39C12',
  },
  btnText: {
    fontSize: 16,
    fontWeight: '600',
    color: '#fff',
  },
});

export default App;
