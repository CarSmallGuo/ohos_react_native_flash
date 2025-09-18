/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
const fs = require('fs').promises;
const path = require('path');

async function rename() {
  const dir = './harmony';
  const files = await fs.readdir(dir);
  const file = files.find(f => /^rnoh-hvigor-plugin-\d+(\.\d+){2}\.tgz$/.test(f));
  if (!file) {
    return;
  }
  await fs.rename(path.join(dir, file), path.join(dir, 'rnoh-hvigor-plugin.tgz'));
}

rename().catch(console.error);
