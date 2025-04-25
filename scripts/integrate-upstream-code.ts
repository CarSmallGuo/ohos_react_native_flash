import fs from 'node:fs';
import pathUtils from 'node:path';
import { execSync } from 'child_process';
import { unlinkSync } from 'fs';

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

syncJS('delegates');
syncJS('Libraries');
syncJS('src');
syncJS('types');

function syncJS(pathRelativeToRNRoot: string) {
  removeUntrackedFiles(pathUtils.join(rnohPkgRootPath, pathRelativeToRNRoot));
  fs.cpSync(
    pathUtils.join(reactNativePkgRootPath, pathRelativeToRNRoot),
    pathUtils.join(rnohPkgRootPath, pathRelativeToRNRoot),
    { recursive: true }
  );
  console.log(`synced "${pathRelativeToRNRoot}"`);
}

function removeUntrackedFiles(dirPath: string): void {
  try {
    const stdout = execSync('git ls-files --others', {
      cwd: dirPath,
      encoding: 'utf-8',
    });
    const files = stdout.split('\n').filter((file) => file);

    files.forEach((file) => {
      const fullPath = pathUtils.resolve(dirPath, file);
      unlinkSync(fullPath);
    });
  } catch (error) {
    console.error('Error removing untracked files:', error);
  }
}
