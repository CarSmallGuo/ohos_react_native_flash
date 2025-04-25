import fs from 'node:fs';
import pathUtils from 'node:path';

const repoRootPath = pathUtils.resolve(__dirname, '..');
const rnohPkgRootPath = pathUtils.join(
  repoRootPath,
  'packages',
  'react-native-harmony'
);
const reactNativePkgRootPath = pathUtils.join(
  repoRootPath,
  'packages',
  'react-native-core',
  'packages',
  'react-native'
);

function syncJS(pathRelativeToRNRoot: string) {
  fs.cpSync(
    pathUtils.join(reactNativePkgRootPath, pathRelativeToRNRoot),
    pathUtils.join(rnohPkgRootPath, pathRelativeToRNRoot),
    { recursive: true }
  );
  console.log(`synced "${pathRelativeToRNRoot}"`);
}

syncJS('delegates');
syncJS('Libraries');
syncJS('src');
syncJS('types');
