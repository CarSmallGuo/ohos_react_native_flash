/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
'use strict';

/**
 * ensurePropTypes(target, map?)
 *
 * Minimal shim for RN 0.61 compatibility.
 *
 * Contract:
 * - `map` is a mapping: { propName: singletonKey }.
 * - For each entry we attach a no-op validator taken from
 *   getNoopPropType(singletonKey). Each singletonKey yields a stable,
 *   shared function (with .isRequired). Different keys → different singletons.
 *
 * Defaults:
 * - If `map` is omitted, we use { style: 'style' }.
 * - This mirrors how legacy code reused the same validator for various props,
 *   e.g. { style: 'style', contentContainerStyle: 'style' }.
 *
 * Properties:
 * - Idempotent: existing keys are never overwritten.
 * - Defensive: silently ignores assignment errors if `propTypes` is non-writable.
 *
 * Examples:
 *   // classic: both props share the same style singleton
 *   ensurePropTypes(ScrollView, { style: 'style', contentContainerStyle: 'style' });
 *
 *   // custom: different singletons (if you need them)
 *   ensurePropTypes(MyComp, {
 *     style: 'style',
 *     hitSlop: 'edgeInsets',     // will use getNoopPropType('edgeInsets')
 *     thumbTintColor: 'color',   // will use getNoopPropType('color')
 *   });
 *
 *   // referential guarantees:
 *   // DeprecatedViewPropTypes.style === View.propTypes.style === ScrollView.propTypes.contentContainerStyle
 */

const getNoopPropType = require('./getNoopPropType');

function ensurePropTypes(target, map) {
  if (!target) {
    return target;
  }

  const finalMap = map && Object.keys(map).length ? map : {style: 'style'};
  const base = target.propTypes || {};
  const next = {...base};

  let changed = false;

  for (const [propName, singletonKey] of Object.entries(finalMap)) {
    if (!Object.prototype.hasOwnProperty.call(next, propName)) {
      // one stable validator per `singletonKey`
      next[propName] = getNoopPropType(singletonKey || 'style');
      changed = true;
    }
  }

  if (changed) {
    try {
      target.propTypes = next;
    } catch {
      // Ignore if propTypes is read-only / not assignable
    }
  }
  return target;
}

module.exports = ensurePropTypes;
module.exports.default = module.exports;
