/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

export const BuildProfile = {
  apiType: "stageMode",
  targets: [
    {
      name: "default",
      runtimeOS: "HarmonyOS",
    }
  ]
};

export const BuildOptionSetOfRelease = [
  {
    name: "release",
    externalNativeOptions: {
      path: "./src/main/cpp/CMakeLists.txt",
      arguments: "",
      cppFlags: ""
    },
    nativeLib: {
      headerPath: ["./src/main/cpp/include"],
      librariesInfo: [
        {
          name: "librnoh.so",
          linkLibraries: [
            "libace_napi.z.so",
            "libace_ndk.z.so",
            "librawfile.z.so",
            "libhilog_ndk.z.so",
            "libnative_vsync.so",
            "libnative_drawing.so",
            "libhitrace_ndk.z.so",
            "libqos.so",
            "react-native-openharmony::folly_runtime",
            "react-native-openharmony::glog",
            "react-native-openharmony::jsi",
            "react-native-openharmony::react_debug",
            "react-native-openharmony::react_render_attributedstring",
            "react-native-openharmony::react_nativemodule_core",
            "react-native-openharmony::react_codegen_rncore",
            "react-native-openharmony::react_render_componentregistry",
            "react-native-openharmony::react_render_core",
            "react-native-openharmony::react_render_debug",
            "react-native-openharmony::react_render_graphics",
            "react-native-openharmony::react_render_imagemanager",
            "react-native-openharmony::react_render_mapbuffer",
            "react-native-openharmony::rrc_image",
            "react-native-openharmony::rrc_text",
            "react-native-openharmony::rrc_textinput",
            "react-native-openharmony::rrc_scrollview",
            "react-native-openharmony::rrc_view",
            "react-native-openharmony::runtimeexecutor",
            "react-native-openharmony::yoga"
          ]
        }
      ]
    }
  }
];

export const BuildOptionSetOfABC = BuildOptionSetOfRelease.map(item => {
  return {
    ...item,
    arkOptions: {
      byteCodeHar: true,
    }
  };
});
