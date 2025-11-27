/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import { execSync } from 'child_process';

const args = process.argv.slice(2);
let port = '8081';
let metroArgs = '';

for (const arg of args) {
  if (arg.startsWith('--port=')) {
    port = arg.split('=')[1];
  }
  // Keep all arguments to forward to react-native start
  metroArgs += ` ${arg}`;
}

const commands = [
  'npm run codegen',
  `hdc rport tcp:${port} tcp:${port}`,
  `react-native start${metroArgs}`,
];

try {
  for (const command of commands) {
    execSync(command, {stdio: 'inherit'});
  }
} catch (error) {
  console.error('\n*** ERROR during script execution ***');
  process.exit(1);
}
