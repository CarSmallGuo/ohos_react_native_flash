import React from 'react';
import {Button, I18nManager, SafeAreaView, Text} from 'react-native';

export function I18nManagerExample() {
  const [RTLAllowed, setRTLAllowed] = React.useState(true);
  const [RTLForced, setRTLForced] = React.useState(false);

  const toggleRTLAllowed = React.useCallback(() => {
    setRTLAllowed(v => !v);
  }, []);

  const toggleRTLForced = React.useCallback(() => {
    setRTLForced(v => !v);
  }, []);

  React.useEffect(() => {
    I18nManager.allowRTL(RTLAllowed);
  }, [RTLAllowed]);

  React.useEffect(() => {
    I18nManager.forceRTL(RTLForced);
  }, [RTLForced]);

  return (
    <SafeAreaView style={{flex: 1}}>
      <Text style={{color: 'white'}}>
        {RTLAllowed ? 'RTL Allowed' : 'RTL Not Allowed'}
        {RTLForced ? 'RTL Forced' : 'RTL Not Forced'}
      </Text>
      <Button title="Toggle RTLAllowed" onPress={toggleRTLAllowed} />
      <Button title="Toggle RTLForced" onPress={toggleRTLForced} />
      <Text style={{color: 'white'}}>
        I18nManager.isRTL = {I18nManager.isRTL ? 'True' : 'False'}
        I18nManager.getConstants().isRTL ={' '}
        {I18nManager.getConstants().isRTL ? 'True' : 'False'}
        I18nManager.doLeftAndRightSwapInRTL ={' '}
        {I18nManager.doLeftAndRightSwapInRTL ? 'True' : 'False'}
        I18nManager.getConstants().doLeftAndRightSwapInRTL ={' '}
        {I18nManager.getConstants().doLeftAndRightSwapInRTL ? 'True' : 'False'}
        I18nManager.getConstants().localeIdentifier ={' '}
        {I18nManager.getConstants().localeIdentifier}
      </Text>
    </SafeAreaView>
  );
}
