/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
const fs = require('fs').promises;

async function sync() {
  const dir = './harmony';
  const files = await fs.readdir(dir);
  const file = files.find(f => /^rnoh-hvigor-plugin-\d+(\.\d+){2}\.tgz$/.test(f));
  if (!file) {
    return;
  }
  const configFilePath = '../tester/harmony/hvigor/hvigor-config.json5';
  const fileContent = await fs.readFile(configFilePath, 'utf8');
  const updatedContent = fileContent.replace(/rnoh-hvigor-plugin-\d+(\.\d+){2}\.tgz/g, file);
  await fs.writeFile(configFilePath, updatedContent, 'utf8');
}

sync().catch(console.error);
