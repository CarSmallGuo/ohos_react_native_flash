import {Platform} from 'react-native';
import {TestSuite} from '@rnoh/testerino';
import {TestCase} from '../components';
import {useEnvironment} from '../contexts';

export function PlatformConstantsTest() {
  const {
    env: {driver},
  } = useEnvironment();

  return (
    <TestSuite name="PlatformConstants">
      <TestCase.Logical
        skip={{android: true, harmony: false}}
        itShould="use 'harmony' as platform name"
        fn={({expect}) => {
          expect(Platform.OS).to.be.eq('harmony');
        }}
      />
      <TestCase.Logical
        skip={{android: true, harmony: !driver}}
        itShould="specify platform version"
        tags={['sequential']}
        fn={async ({expect}) => {
          expect(await driver?.getSystemParam('const.ohos.fullname')).to.eq(
            Platform.Version.toString(),
          );
        }}
      />
      <TestCase.Logical
        itShould="not be running in tv mode"
        fn={({expect}) => {
          expect(Platform.isTV).to.be.false;
        }}
      />
      <TestCase.Logical
        skip={{android: true, harmony: false}}
        itShould="select Platform properly"
        fn={({expect}) => {
          expect(
            Platform.select({
              android: 'a',
              ios: 'i',
              native: 'n',
              harmony: 'h',
            }),
          ).to.be.eq('h');
        }}
      />
      <TestCase.Logical
        itShould="provide some RN version"
        fn={({expect}) => {
          expect(Platform.constants.reactNativeVersion).to.be.not.undefined;
          expect(Platform.constants.reactNativeVersion.major).to.be.not
            .undefined;
          expect(Platform.constants.reactNativeVersion.minor).to.be.not
            .undefined;
          expect(Platform.constants.reactNativeVersion.patch).to.be.not
            .undefined;
        }}
      />
      <TestCase.Logical
        itShould="provide some value for isTesting"
        fn={({expect}) => {
          expect(typeof Platform.constants.isTesting).to.be.eq('boolean');
        }}
      />
      <TestCase.Logical
        itShould="specify product model"
        tags={['sequential']}
        skip={{android: true, harmony: !driver}}
        fn={async ({expect}) => {
          if (Platform.OS === 'harmony') {
            expect(await driver?.getSystemParam('const.product.model')).to.eq(
              Platform.constants.Model,
            );
          }
        }}
      />
    </TestSuite>
  );
}
