/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
'use strict';

const React = require('react');
const {Text, View} = require('react-native');

const engine = global.HermesInternal ? 'Hermes' : 'JSVM';
console.log('RNOH JS engine =', engine);

function evaluateParsing(label, input) {
  const rows = [];

  // Date.parse → timestamp (ms) or NaN
  let parseTs = NaN;
  try {
    parseTs = Date.parse(input);
  } catch (e) {
    parseTs = NaN;
  }
  const parseValue = Number.isFinite(parseTs) ? String(parseTs) : 'NaN';
  rows.push(['Date.parse', parseValue]);

  // new Date(string) → ISO string or 'Invalid Date'
  let dateValue = 'Invalid Date';
  try {
    const d = new Date(input);
    if (Number.isFinite(d.getTime())) {
      dateValue = d.toISOString() + ' (ms=' + d.getTime() + ')';
    }
  } catch (e) {
    dateValue = 'Invalid Date';
  }
  rows.push(['new Date(string)', dateValue]);

  return (
    <View key={label} style={{marginTop: 8}}>
      <Text style={{fontWeight: '600'}}>{label}</Text>
      <Text>input: {input}</Text>
      {rows.map(([name, value]) => (
        <Text key={name}>
          {name}: {value}
        </Text>
      ))}
    </View>
  );
}

const DateParsingInteropTest = () => {
  const yyyy = '2024';
  const mm = '01';
  const dd = '15';

  const cases = [
    ['YYYY-MM-DD', '2024-01-15'],
    ['YYYY/MM/DD', '2024/01/15'],
    // ['YYYY-MM-DDTHH:mm:ssZ', '2024-01-15T12:34:56Z'],
    // ['YYYY/MM/DD HH:mm:ss', '2024/01/15 12:34:56'],
    // Template literals
    ['TL YYYY-MM-DD', `${yyyy}-${mm}-${dd}`],
    ['TL YYYY/MM/DD', `${yyyy}/${mm}/${dd}`],
    // ['TL YYYY-MM-DDTHH:mm:ssZ', `${yyyy}-${mm}-${dd}T12:34:56Z`],
    // ['TL YYYY/MM/DD HH:mm:ss', `${yyyy}/${mm}/${dd} 12:34:56`],
  ];

  const EngineBadge = () => {
    const engine = global.HermesInternal ? 'Hermes' : 'JSC/JSVM';
    return <Text style={{opacity: 0.5}}>Engine: {engine}</Text>;
  }

  return (
    <View style={{padding: 12}}>
      <EngineBadge />
      <Text style={{fontWeight: '600'}}>[RNOH] Date parsing behavior</Text>
      <Text>Compare parsing of hyphen vs slash date formats.</Text>
      {cases.map(([label, input]) => evaluateParsing(`${label} (${input})`, input))}
    </View>
  );
};

exports.title = '[RNOH] Date parsing behavior';
exports.description = 'Compares Date.parse and new Date for YYYY-MM-DD vs YYYY/MM/DD.';
exports.examples = [
  {
    title: 'Run',
    render() {
      return <DateParsingInteropTest />;
    },
  },
];
