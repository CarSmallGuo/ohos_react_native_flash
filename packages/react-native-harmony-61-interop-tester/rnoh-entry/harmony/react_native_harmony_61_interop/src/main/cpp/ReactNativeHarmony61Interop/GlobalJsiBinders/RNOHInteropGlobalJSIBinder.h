#pragma once
#include <RNOH/GlobalJSIBinder.h>

namespace rnoh {

class RNOHInteropGlobalJSIBinder : public GlobalJSIBinder {
 public:
  using GlobalJSIBinder::GlobalJSIBinder;

  void createBindings(
      facebook::jsi::Runtime& rt,
      std::shared_ptr<TurboModuleProvider> _) override {
    rt.global().setProperty(rt, "__RNOH_INTEROP_TARGET_VERSION__", 61);
  };
};

} // namespace rnoh