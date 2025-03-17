import {exec, execSync} from 'node:child_process';
import {glob} from 'glob';
import pathUtils from 'node:path';

async function execGitDiffCommand(command: string): Promise<string[]> {
  return new Promise((resolve, reject) => {
    exec(command, (error, stdout) => {
      if (error) {
        reject(error);
        return;
      }
      const files = stdout.trim().split('\n').filter(Boolean);
      resolve(files);
    });
  });
}

export async function findChangedFiles(): Promise<Set<string>> {
  try {
    const currentBranch = execSync('git branch --show-current')
      .toString()
      .trim();
    const revList = execSync(
      `git rev-list --exclude ${currentBranch} --branches -1`,
    )
      .toString()
      .trim();
    const diffFromBranchCmd = `git diff --name-only --diff-filter=d ${revList} HEAD`;
    const diffUnstagedCmd = 'git diff --name-only --diff-filter=d';
    const diffStagedCmd = 'git diff --name-only --diff-filter=d --cached';
    const result = await Promise.all([
      execGitDiffCommand(diffFromBranchCmd),
      execGitDiffCommand(diffUnstagedCmd),
      execGitDiffCommand(diffStagedCmd),
    ]);
    return new Set(result.flat());
  } catch (error) {
    console.error(error);
    return new Set();
  }
}

export async function findChangedCppFiles(): Promise<Set<string>> {
  const changedFiles = await findChangedFiles();
  for (const path of changedFiles) {
    if (
      (!path.endsWith('.cpp') && !path.endsWith('.h')) ||
      path.includes('third-party') ||
      path.includes('generated') ||
      path.includes('patches')
    ) {
      changedFiles.delete(path);
    }
  }
  return changedFiles;
}

async function findFirstFile(
  directory: string,
  filename: string,
): Promise<string | null> {
  try {
    const files = await glob(`${directory}/**/${filename}`, {nodir: true});
    return files.length > 0 ? files[0] : null;
  } catch (err) {
    console.error(`Error searching for ${filename}: ${err}`);
    return null;
  }
}

async function getClangFormatPath(): Promise<string> {
  const sdkHome = process.env.DEVECO_SDK_HOME;
  if (!sdkHome) {
    console.error('DEVECO_SDK_HOME environment variable is not set');
    process.exit(1);
  }
  const clangFormatPath = await findFirstFile(
    pathUtils.join(sdkHome, '..'),
    'clang-format',
  );
  if (!clangFormatPath) {
    console.error('clang-format not found in DEVECO_SDK_HOME');
    process.exit(1);
  }
  return clangFormatPath;
}

function stringifyFilePaths(changedFiles: Set<string>): string {
  let filesStringified = '';
  for (const file of changedFiles) {
    filesStringified += `../../${file} `;
  }
  return filesStringified;
}

async function checkClangFormat(): Promise<void> {
  try {
    const clangFormatPath = await getClangFormatPath();
    const changedFiles = await findChangedCppFiles();
    if (changedFiles.size === 0) {
      return;
    }
    const command = `${clangFormatPath} --dry-run --Werror --style=file:../../.clang-format ${stringifyFilePaths(changedFiles)}`;
    try {
      execSync(command, {stdio: 'inherit'});
    } catch (error) {
      console.error('Error: clang-format check failed');
      process.exit(1);
    }
  } catch (error) {
    console.error(error);
  }
}

async function clangFormat(): Promise<void> {
  try {
    const clangFormatPath = await getClangFormatPath();
    const changedFiles = await findChangedCppFiles();
    if (changedFiles.size === 0) {
      return;
    }
    const command = `${clangFormatPath} -i ${stringifyFilePaths(changedFiles)} --style=file:../../.clang-format`;
    try {
      execSync(command, {stdio: 'inherit'});
    } catch (error) {
      console.error('Error: clang-format check failed');
      process.exit(1);
    }
  } catch (error) {
    console.error(error);
    process.exit(1);
  }
}

if (require.main === module) {
  (async () => {
    try {
      if (process.argv.length > 2 && process.argv[2] === '--check') {
        await checkClangFormat();
      } else {
        await clangFormat();
      }
    } catch (error) {
      console.error('Error:', error);
    }
  })();
}
