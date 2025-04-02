/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import React from "react";
import { useState } from "react";
import { Text, View } from "react-native";
export default function MeasureComponent(props: {
  children: React.ReactNode;
  markerName: string;
  title: string;
}): JSX.Element {
  const [renderTime, setRenderTime] = useState<number | null>(null);
  return (
    <>
      {renderTime != null ? (
        <Text>
          Took {renderTime}ms to render {props.title}
        </Text>
      ) : null}
      <View
        style={{
          margin: 10,
          height: 5,
          width: "100%",
          backgroundColor: "black",
        }}
      />
      {props.children}
    </>
  );
}
