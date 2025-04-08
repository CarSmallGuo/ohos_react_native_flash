/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import { AppRegistry } from "react-native";
import RNDiplomacyApp from "./src/RNDiplomacyApp";
import { name as appName } from "./app.json";

AppRegistry.registerComponent(appName, () => RNDiplomacyApp);
