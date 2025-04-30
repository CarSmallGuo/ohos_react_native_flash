/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import { Logger } from "../../common/Logger";
import { CommandExecutor } from "../../common/CommandExecutor";
import { CodegenConfig, Subtask } from "../../types";
import * as pathUtils from "node:path";

export type CodegenSubtaskInput = CodegenConfig | null;

export class CodegenSubtask implements Subtask {
  constructor(
    private commandExecutor: CommandExecutor,
    private logger: Logger,
    private nodeModulesPath: string,
    private input: CodegenSubtaskInput
  ) {}

  run(): void {
    if (this.input === null) {
      this.logger.warn("[codegen] skipped");
      return;
    }
    const result = this.commandExecutor.run(
      pathUtils.join(this.nodeModulesPath, ".bin", "react-native") +
        " codegen-harmony",
      this.input
    );
    this.logger.info(`[codegen]\n${result}`);
  }
}
