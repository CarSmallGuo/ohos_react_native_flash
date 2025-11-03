/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
import React, {useEffect, useState} from 'react';
import {Driver} from '@rnoh/react-native-harmony-test-kit';

export const AppParamsContext = React.createContext(undefined);

export type EnvCtxType = {
  driver?: Driver;
};

const EnvCtx = React.createContext<EnvCtxType>({});

export const Environment = ({children}: {children: any}) => {
  const [driver, setDriver] = useState<Driver>();

  useEffect(() => {
    (async () => {
      const driver_ = await Driver.create('localhost', 8088);
      setDriver(driver_);
    })();
  }, []);

  return (
    <EnvCtx.Provider
      value={{
        driver: driver,
      }}>
      {children}
    </EnvCtx.Provider>
  );
};

export function useEnvironment() {
  return {env: React.useContext(EnvCtx)!};
}
