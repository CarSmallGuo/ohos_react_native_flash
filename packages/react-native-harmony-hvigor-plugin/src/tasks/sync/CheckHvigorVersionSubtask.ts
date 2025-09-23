/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
import { Logger } from "../../common/Logger";
import fs from "node:fs";
import * as pathUtils from "node:path";
import JSON5 from 'json5';

export class CheckHvigorVersionSubtask {
  constructor(
    private logger: Logger,
  ) {}

  async run(): Promise<void> {
    const configFilePath = './hvigor/hvigor-config.json5';
    const fileContent = await fs.promises.readFile(configFilePath, 'utf8');
    const hvigorConfig = JSON5.parse(fileContent);
    const rnohPluginPath = hvigorConfig.dependencies['@rnoh/hvigor-plugin']?.replace('file:', '');
    if (!rnohPluginPath) {
      return;
    }
    const files = await fs.promises.readdir(pathUtils.join('./hvigor', rnohPluginPath, '..'));
    const file = files.find(f => /^rnoh-hvigor-plugin-\d+(\.\d+){2}\.tgz$/.test(f));
    if (!file) {
      this.logger.info('[@rnoh/hvigor-plugin] skip');
      return;
    }
    const updatedContent = fileContent.replace(/rnoh-hvigor-plugin-\d+(\.\d+){2}\.tgz/g, file);
    await fs.promises.writeFile(configFilePath, updatedContent, 'utf8');
    this.logger.info(`[@rnoh/hvigor-plugin] synced`);
  }
}
