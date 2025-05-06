/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import { exec } from "child_process";
import { glob } from "glob";

async function runMarkdownLinkCheck(filePath: string): Promise<void> {
  return new Promise((resolve, reject) => {
    exec(`npx markdown-link-check ${filePath}`, (error, stdout, stderr) => {
      if (error?.message.includes("ERROR")) {
        return reject(error);
      }
      if (stderr.includes("ERROR")) {
        return reject(stdout);
      }
      resolve();
    });
  });
}

(async () => {
  try {
    console.log("🧐 Checking links in Markdown files");

    const markdownFiles = await glob("./docs/**/*.md");
    markdownFiles.push("./README.md");

    await Promise.all(markdownFiles.map(runMarkdownLinkCheck));

    console.log("👌 All checks completed");
  } catch (error) {
    console.error("☹️  Error occurred during the link verification process");
    console.error(error);
    process.exit(1);
  }
})();
