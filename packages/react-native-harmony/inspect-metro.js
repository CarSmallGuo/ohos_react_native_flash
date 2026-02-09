/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

const fs = require('fs');
const path = require('path');

function log(title) {
  console.log('\n==== ' + title + ' ====');
}

function safeRequireResolve(mod) {
  try {
    return require.resolve(mod);
  } catch (e) {
    return null;
  }
}

function exists(p) {
  try {
    return fs.existsSync(p);
  } catch {
    return false;
  }
}

/**
 * 1. metro 是否存在 & 安装路径
 */
log('metro resolve');

const metroEntry = safeRequireResolve('metro');
if (!metroEntry) {
  console.error('❌ metro is NOT resolvable');
  process.exit(1);
}

console.log('metro entry:', metroEntry);

/**
 * 2. metro 根目录
 */
const metroRoot = metroEntry.includes('/node_modules/')
  ? metroEntry.slice(0, metroEntry.lastIndexOf('/node_modules/') + 14) +
    'metro'
  : path.dirname(metroEntry);

console.log('metro root:', metroRoot);

/**
 * 3. metro 版本
 */
log('metro version');

try {
  const pkg = require(path.join(metroRoot, 'package.json'));
  console.log('version:', pkg.version);
} catch (e) {
  console.error('❌ cannot read metro/package.json');
}

/**
 * 4. metro 顶层目录结构
 */
log('metro top-level dirs');

try {
  const files = fs.readdirSync(metroRoot);
  files.forEach(f => {
    const stat = fs.statSync(path.join(metroRoot, f));
    if (stat.isDirectory()) {
      console.log('dir:', f);
    }
  });
} catch (e) {
  console.error('❌ failed to read metro root');
}

/**
 * 5. 关键文件探测
 */
log('critical files check');

const targets = [
  'src/DeltaBundler/Serializers/baseJSBundle.js',
  'private/DeltaBundler/Serializers/baseJSBundle.js',
  'src/lib/bundleToString.js',
  'private/lib/bundleToString.js',
];

targets.forEach(rel => {
  const abs = path.join(metroRoot, rel);
  console.log(
    exists(abs) ? '✅ FOUND' : '❌ MISSING',
    rel
  );
});
