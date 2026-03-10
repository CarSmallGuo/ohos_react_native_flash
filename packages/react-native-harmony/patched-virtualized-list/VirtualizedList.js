/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

'use strict';

const {
  VirtualizedList: BaseVirtualizedList,
} = require('@react-native/virtualized-lists');

class VirtualizedList extends BaseVirtualizedList {
  _maybeCallOnEdgeReached() {
    const {data, getItemCount} = this.props;
    // Guard empty-list sentinel state to avoid false end-reached signals.
    if (!(getItemCount(data) - 1 >= 0)) {
      return;
    }

    super._maybeCallOnEdgeReached();
  }
}

module.exports = VirtualizedList;
module.exports.default = VirtualizedList;