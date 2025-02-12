import React from 'react';
import {
    View,
    StyleSheet,
    TurboModuleRegistry
} from 'react-native';

export function getTurboModules() {
    let miotSDK = TurboModuleRegistry.getEnforcing('SampleTurboModule');
    miotSDK["test"] = '12321';
    // miotSDK可以新增属性则代表修补成功
    console.log(miotSDK);
    return (
        <View style={styles.container}>
        </View>
    );
}

const styles = StyleSheet.create({
    container: {
        flex: 1,
        justifyContent: 'center',
        alignItems: 'center',
        backgroundColor: '#f5f5f5',
    },
    title: {
        fontSize: 18,
        marginBottom: 20,
        fontWeight: 'bold',
    },
    spacing: {
        height: 20,
    },
});
