const { exec } = require("child_process");
const { glob } = require("glob");

async function runMarkdownLinkCheck(filePath) {
  return new Promise((resolve, reject) => {
    exec(`npx markdown-link-check ${filePath}`, (error, stdout, stderr) => {
      if (stderr) {
        console.error(`In ${filePath}:`, stderr);
        return reject(error);
      }
      resolve(stdout);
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
    console.error("☹️ Error occurred during the link verification process.");
    process.exit(1);
  }
})();
