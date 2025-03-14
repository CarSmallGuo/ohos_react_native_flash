/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
export type Options = {
  debounceInMs?: number;
};

export class EventEmitter<TArgsByEventType extends Record<string, unknown[]>> {
  private listenersByEventType: Partial<{
    [K in keyof TArgsByEventType]: Set<{ listener: (...args: TArgsByEventType[K]) => void; debounceInMs?: number }>;
  }> = {};
  private lastTriggerTime: Map<(...args: unknown[]) => void, number> = new Map();
  private timerId: Map<(...args: unknown[]) => void, ReturnType<typeof setTimeout>> = new Map();

  public subscribe<TEventType extends keyof TArgsByEventType>(
    eventType: TEventType,
    listener: (...args: TArgsByEventType[TEventType]) => void,
    options?: Options
  ): () => void {
    if (!this.listenersByEventType[eventType]) {
      this.listenersByEventType[eventType] = new Set();
    }
    this.listenersByEventType[eventType]!.add({ listener, debounceInMs: options?.debounceInMs });

    return () => {
      this.listenersByEventType[eventType] = new Set(
        [...(this.listenersByEventType[eventType] || [])].filter(l => l.listener !== listener)
      );
      this.lastTriggerTime.delete(listener);
      this.timerId.delete(listener);
    };
  }

  public emit<TEventType extends keyof TArgsByEventType>(
    eventType: TEventType,
    ...args: TArgsByEventType[TEventType]
  ): void {
    this.listenersByEventType[eventType]?.forEach(({ listener, debounceInMs }) => {
      if (debounceInMs === undefined) {
        listener(...args);
        return;
      }

      const currentTime = Date.now();
      if (!this.lastTriggerTime.get(listener) || currentTime - this.lastTriggerTime.get(listener)! > debounceInMs) {
        if (this.timerId.get(listener)) {
          clearTimeout(this.timerId.get(listener));
          this.timerId.delete(listener);
        }
        listener(...args);
        this.lastTriggerTime.set(listener, currentTime);
      } else {
        if (this.timerId.get(listener)) {
          clearTimeout(this.timerId.get(listener));
        }
        this.timerId.set(
          listener,
          setTimeout(() => {
            listener(...args);
            this.lastTriggerTime.set(listener, Date.now());
            this.timerId.delete(listener);
          }, debounceInMs)
        );
      }
    });
  }
}
