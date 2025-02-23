import {TestSuite} from '@rnoh/testerino';
import React, {useState, useEffect, createRef} from 'react';
import {Appearance, ColorSchemeName, Text, useColorScheme} from 'react-native';
import {Button, TestCase} from '../components';
import {useEnvironment} from '../contexts';

export function AppearanceTest() {
  const [colorScheme, setColorScheme] = useState<ColorSchemeName>(
    Appearance.getColorScheme(),
  );
  const colorSchemeFromHook = useColorScheme();

  const [colorSchemeHistory, setColorSchemeHistory] = useState<
    ColorSchemeName[]
  >([Appearance.getColorScheme()]);

  useEffect(() => {
    const handleColorThemeChange = ({
      colorScheme: newColorScheme,
    }: {
      colorScheme: ColorSchemeName;
    }) => {
      setColorScheme(newColorScheme);
      setColorSchemeHistory(prev => [...prev, newColorScheme]);
    };

    Appearance.addChangeListener(handleColorThemeChange);
  }, []);

  return (
    <TestSuite name="Appearance">
      <TestCase.Logical
        itShould="return sensible value from appearance API"
        fn={({expect}) => {
          expect(Appearance.getColorScheme()).to.oneOf(['light', 'dark', null]);
        }}
      />
      <TestCase.Logical
        itShould="return sensible value from useColorScheme hook"
        fn={({expect}) => {
          expect(colorSchemeFromHook).to.be.oneOf(['light', 'dark', null]);
        }}
      />
      <ColorSchemeTestCase colorScheme="light" />
      <ColorSchemeTestCase colorScheme="dark" />
      <TestCase.Example itShould="show current colorScheme and history">
        <Button
          label="set dark"
          onPress={() => {
            Appearance.setColorScheme('dark');
          }}
        />
        <Button
          label="set light"
          onPress={() => {
            Appearance.setColorScheme('light');
          }}
        />
        <Button
          label="set null (initial colorScheme)"
          onPress={() => {
            Appearance.setColorScheme(null);
          }}
        />
        <Text>{colorScheme}</Text>
        <Text>{'useColorScheme:' + colorSchemeFromHook}</Text>
        <Text>
          {colorSchemeHistory
            .map(oldColorScheme => (oldColorScheme ? oldColorScheme : 'null'))
            .join(', ')}
        </Text>
      </TestCase.Example>
    </TestSuite>
  );
}

const ColorSchemeTestCase = ({colorScheme}: {colorScheme: ColorSchemeName}) => {
  const {
    env: {driver},
  } = useEnvironment();
  return (
    <TestCase.Automated
      // tags={['sequential']} pauses tester???
      itShould={`set colorScheme to ${colorScheme}`}
      initialState={{
        colorScheme: undefined as ColorSchemeName,
        ref: createRef<React.ElementRef<typeof Button>>(),
      }}
      arrange={({setState, reset, state, done}) => (
        <Button
          ref={state.ref}
          label={`set ${colorScheme}`}
          onPress={() => {
            Appearance.setColorScheme(colorScheme);
            setTimeout(() => {
              setState(prevState => ({
                ...prevState,
                colorScheme: Appearance.getColorScheme(),
              }));
              done();
            }, 200);
          }}
        />
      )}
      act={async ({state}) => {
        await driver?.click({ref: state.ref});
      }}
      assert={({expect, state}) => {
        expect(state.colorScheme).to.be.eq(colorScheme);
      }}
    />
  );
};
