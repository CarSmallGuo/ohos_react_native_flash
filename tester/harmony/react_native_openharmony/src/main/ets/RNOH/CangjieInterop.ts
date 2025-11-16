export interface CangjieBridgeLib{
  initGlobalFuncs: (context: Context, cachedir: string) => void,
  initRnInstance: (rnInstanceId: number) => void
}
