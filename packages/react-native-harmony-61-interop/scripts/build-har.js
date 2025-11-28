/*
 * Copyright (c) 2025 Huawei Device Co., Ltd. All rights reserved
 * Use of this source code is governed by a MIT license that can be
 * found in the LICENSE file.
 */
// @ts-check
const { execSync } = require('node:child_process');
const fs = require('node:fs');
const { glob } = require('glob');
const pathUtils = require('node:path');

const TESTER_HARMONY_PROJECT_PATH = pathUtils.resolve(
  `${__dirname}/../../react-native-harmony-61-interop-tester/rnoh-entry/harmony`
);
const TARGET_MODULE_NAME = 'react_native_harmony_61_interop';
const OUTPUT_DIR = pathUtils.resolve(`${__dirname}/../harmony`);

(async () => {
  if (!fs.existsSync(TESTER_HARMONY_PROJECT_PATH)) {
    console.error(TESTER_HARMONY_PROJECT_PATH, "doesn't exist");
    process.exit(1);
  }

  const DEVECO_SDK_HOME = process.env.DEVECO_SDK_HOME;

  if (!DEVECO_SDK_HOME) {
    console.error('DEVECO_SDK_HOME is undefined');
    process.exit(1);
  }

  if (fs.existsSync(OUTPUT_DIR)) {
    const outputFilePath = pathUtils.join(
      OUTPUT_DIR,
      `${TARGET_MODULE_NAME}.har`
    );
    if (outputFilePath) {
      fs.rmSync(outputFilePath, {force: true}); // ignore exception when path does not exist
    }
    fs.rmdirSync(OUTPUT_DIR);
  }
  fs.mkdirSync(OUTPUT_DIR);

  const basePath = pathUtils.join(DEVECO_SDK_HOME, '..');
  const nodePath = await findFirstFile(
    basePath,
    'node' + (process.platform === 'win32' ? '.exe' : '')
  );
  const hvigorwPath = await findFirstFile(basePath, 'hvigorw.js');

  const ohpmPath = await findFirstFile(
    basePath,
    'ohpm' + (process.platform === 'win32' ? '.exe' : '')
  );

  try {
    execSync(
      `"${ohpmPath}" install --all --registry https://repo.harmonyos.com/ohpm/ --strict_ssl true`,
      {
        stdio: 'inherit',
        cwd: TESTER_HARMONY_PROJECT_PATH,
      }
    );
    const buildSourceHarCommand = `"${nodePath}" "${hvigorwPath}" --mode module -p product=default -p module=${TARGET_MODULE_NAME}@default -p buildMode=debug assembleHar --analyze=false --parallel --incremental --no-daemon`;
    execSync(buildSourceHarCommand, {
      stdio: 'inherit',
      cwd: TESTER_HARMONY_PROJECT_PATH,
    });
    fs.copyFileSync(
      `${TESTER_HARMONY_PROJECT_PATH}/${TARGET_MODULE_NAME}/build/default/outputs/default/${TARGET_MODULE_NAME}.har`,
      `${OUTPUT_DIR}/${TARGET_MODULE_NAME}.har`
    );
    process.exit(0);
  } catch (error) {
    console.error('Command execution failed:', error);
    process.exit(1);
  }
})();

/**
 * @param {string} directory
 * @param {string} filename
 */
async function findFirstFile(directory, filename) {
  try {
    const files = await glob(`${directory}/**/${filename}`, { nodir: true });
    return files.length > 0 ? files[0] : null;
  } catch (err) {
    console.error(`Error searching for ${filename}: ${err}`);
    return null;
  }
}
