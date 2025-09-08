export default class AsyncLocker {
  ModifyRunning: Promise<Object> | null
  MultiGetRunning: Promise<[Object, [string,string][] | null]> | null
  GetAllKeysRunning: Promise<[Object, string[] | null]> | null

  constructor() {
    this.ModifyRunning = null;
    this.MultiGetRunning = null;
    this.GetAllKeysRunning = null;
  }
}


