// @ts-check
const pathUtils = require('path');
const { execSync } = require('child_process');
const DEVECO_SDK_HOME = process.env.DEVECO_SDK_HOME;

if (!DEVECO_SDK_HOME) {
  console.error('DEVECO_SDK_HOME is undefined');
  process.exit(1);
}

const nodePath = pathUtils.join(
  DEVECO_SDK_HOME,
  '..',
  'tools',
  'node',
  'bin',
  'node'
);

const hvigorwPath = pathUtils.join(
  DEVECO_SDK_HOME,
  '..',
  'tools',
  'hvigor',
  'bin',
  'hvigorw.js'
);

const command = `${nodePath} ${hvigorwPath} --mode module -p product=default -p module=react_native_openharmony@default -p buildMode=release assembleHar --analyze=normal --parallel --incremental --daemon`;

try {
  execSync(command, { stdio: 'inherit', cwd: '../tester/harmony' });
  process.exit(0);
} catch (error) {
  console.error('Command execution failed:', error);
  process.exit(1);
}
