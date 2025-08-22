import setAndForwardRef from '../../Utilities/setAndForwardRef';

export function processRef(ref) {
  if (global.__RNOH_INTEROP_TARGET_VERSION__ !== 61) {
    return ref;
  }
  return setAndForwardRef({
    getForwardedRef: () => ref,
    setLocalRef: (localRef) => {
      if (localRef != null && localRef.getNode == null) {
        localRef.getNode = () => {
          console.warn(
            '%s: Calling `getNode()` on the ref of an Animated component ' +
              'is no longer necessary. You can now directly use the ref ' +
              'instead. This method will be removed in a future release.',
            localRef.constructor.name ?? '<<anonymous>>'
          );
          return localRef;
        };
      }
    },
  });
}
