/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

'use strict';

/**
 * Patch description:
 *
 * This patch modifies VirtualizedList for interop to resolve
 * inconsistencies between React Native 0.61 and 0.77. The primary issue affects
 * the logic that triggers `onEndReached`.
 *
 * In RN 0.77, the old `_maybeCallOnEndReached` method (RN 0.61) was replaced by
 * `_maybeCallOnEdgeReached`, which handles both `onStartReached` and
 * `onEndReached`. The `_hasDataChangedSinceEndReached` flag
 * was removed. That flag previously prevented `onEndReached` from firing multiple
 * times under certain conditions, and its removal changed scroll behavior in ways
 * that break compatibility.
 *
 * To restore consistent behavior, this patch re-introduces the 0.61 logic:
 *   - `_hasDataChangedSinceEndReached` is added back.
 *   - `onEndReached` is called with 0.61 conditions.
 *   - The `onStartReached` logic is removed, as it did not exist in 0.61.
 *   - componentDidUpdate is overwritten to set the flag `_hasDataChangedSinceEndReached` 
 *
 */

const {
  VirtualizedList: BaseVirtualizedList,
} = require('@react-native/virtualized-lists');

class VirtualizedList extends BaseVirtualizedList {
  _maybeCallOnEdgeReached() {
    const {
      data,  
      getItemCount,
      onEndReached,
      onEndReachedThreshold
    } = this.props;
    
    const { visibleLength, offset } = this._scrollMetrics;

    const distanceFromEnd =
      this._listMetrics.getContentLength() - visibleLength - offset;

    const DEFAULT_THRESHOLD_PX = 2;  

    const endThreshold =
      onEndReachedThreshold != null
        ? onEndReachedThreshold * visibleLength
        : DEFAULT_THRESHOLD_PX;      

    if (
      onEndReached &&
      this.state.cellsAroundViewport.last === getItemCount(data) - 1 &&
      distanceFromEnd <= endThreshold &&
      (this._hasDataChangedSinceEndReached ||
        this._scrollMetrics.contentLength !==
          this._sentEndForContentLength)
    ) {
      // Only call onEndReached once for a given dataset + content length.
      this._hasDataChangedSinceEndReached = false;
      this._sentEndForContentLength = this._scrollMetrics.contentLength;

      onEndReached({ distanceFromEnd });
    }
  }

  componentDidUpdate(prevProps: Props) {
    const {data, extraData} = this.props;
    if (data !== prevProps.data || extraData !== prevProps.extraData) {
      this._hasDataChangedSinceEndReached = true;
    }

    super.componentDidUpdate(prevProps);
  }

  // flag that was was present in 0.61 but was later removed needed for the onEndReached logic
  _hasDataChangedSinceEndReached = true;
}

module.exports = VirtualizedList;
module.exports.default = VirtualizedList;
