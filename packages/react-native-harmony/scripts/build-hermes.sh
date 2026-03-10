#!/bin/bash

if [ -z "$DEVECO_SDK_HOME" ]; then
  echo "Environment variable DEVECO_SDK_HOME is not defined"
  exit 1
fi

HERMES_V1_ENABLED=${HERMES_V1_ENABLED:-false}

HERMES_REPO_URL="https://github.com/facebook/hermes.git"

# NOTE: these variables should be kept in sync with the React Native version RNOH is based off of
REACT_NATIVE_VERSION="0.84.1"
HERMES_TAG="hermes-v0.15.1"
# 515c2b4d8c5214003bb93314df7e52fc2d4f177f
HERMES_V1_BRANCH="250829098.0.0-stable"
HERMES_V1_COMMIT="7f41c52586c320ef8341fa3a7ba10c6c3212bc6f"
HERMES_V1_VERSION="250829098.0.9"
#HERMES_VERSION_NAME=0.15.1
HERMES_V1_VERSION_NAME=250829098.0.9
# https://github.com/facebook/react-native/tree/v0.84.1/packages/react-native/sdks/hermes-engine

SCRIPT_PATH=$(realpath "$0")
SCRIPT_DIR=$(dirname "$SCRIPT_PATH")
THIRD_PARTY_DIR="$SCRIPT_DIR/../../tester/harmony/react_native_openharmony/src/main/cpp/third-party"
OUTPUT_DIR="$SCRIPT_DIR/out"
HERMES_SRC_DIR="$OUTPUT_DIR/hermes"

HERMES_RELEASE_VERSION="for RN $REACT_NATIVE_VERSION"

if [ -d "$HERMES_SRC_DIR" ]; then
  echo "Removing existing Hermes sources at $HERMES_SRC_DIR"
  rm -rf "$HERMES_SRC_DIR"
fi

# clone hermes repository
echo "Cloning hermes"
if [ "$HERMES_V1_ENABLED" = "true" ]; then
  HERMES_RELEASE_VERSION="$HERMES_V1_VERSION"
  git clone --branch "$HERMES_V1_BRANCH" --single-branch "$HERMES_REPO_URL" "$HERMES_SRC_DIR"
  if [ -n "$HERMES_V1_COMMIT" ]; then
    (cd "$HERMES_SRC_DIR" && git checkout "$HERMES_V1_COMMIT")
  fi
else
  git clone -b "$HERMES_TAG" --depth 1 "$HERMES_REPO_URL" "$HERMES_SRC_DIR"
fi
# apply patch
echo
echo "Applying CMakeLists.txt patch to hermes"
if [ "$HERMES_V1_ENABLED" = "true" ]; then
  (cd "$HERMES_SRC_DIR" && git apply "$SCRIPT_DIR/hermesv1_cmakelists.patch")
else
  (cd "$HERMES_SRC_DIR" && git apply "$SCRIPT_DIR/hermes_cmakelists.patch")
fi
if [ $? -ne 0 ]; then
  echo "FAILED to apply patch."
  echo "Fix the CMakeLists.txt file yourself and generate a new patch for this version of hermes before running the build script again."
  echo "See the 'git apply' output for details"
  exit 1
fi
echo

if [ "$HERMES_V1_ENABLED" = "true" ]; then
  # Hermes V1 fails to build on 32-bit (inline asm constraint '=t'); skip armeabi-v7a.
  ARCHITECTURES=("arm64-v8a" "x86_64")
else
  ARCHITECTURES=("armeabi-v7a" "arm64-v8a" "x86_64")
fi
OHOS_SDK_NATIVE_DIR=$DEVECO_SDK_HOME/default/openharmony/native
BUILD_HERMESC_DIR=$OUTPUT_DIR/hermesc
JSI_DIR=$(realpath "$THIRD_PARTY_DIR/rn/ReactCommon/jsi")

# hermes compiler
$OHOS_SDK_NATIVE_DIR/build-tools/cmake/bin/cmake \
  -S$HERMES_SRC_DIR \
  -B$BUILD_HERMESC_DIR \
  -DJSI_DIR=$JSI_DIR \
  -DCMAKE_BUILD_TYPE=Release

$OHOS_SDK_NATIVE_DIR/build-tools/cmake/bin/cmake \
  --build $BUILD_HERMESC_DIR \
  --target hermesc -j 4

for ARCHITECTURE in "${ARCHITECTURES[@]}"; do
  echo "Building Hermes@$ARCHITECTURE"

  BUILD_TARGET_DIRECTORY="$OUTPUT_DIR/${ARCHITECTURE}-output"
  BUILD_LIBRARY_DIRECTORY="$OUTPUT_DIR/${ARCHITECTURE}-lib"

  # hermes engine
  $OHOS_SDK_NATIVE_DIR/build-tools/cmake/bin/cmake \
    -H$HERMES_SRC_DIR \
    -B$BUILD_TARGET_DIRECTORY \
    -GNinja \
    -DCMAKE_SYSTEM_NAME=OHOS \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DCMAKE_SYSTEM_VERSION=1 \
    -DOHOS_ARCH=$ARCHITECTURE \
    -DOHOS_STL=c++_shared \
    -DCMAKE_TOOLCHAIN_FILE=$OHOS_SDK_NATIVE_DIR/build/cmake/ohos.toolchain.cmake \
    -DCMAKE_MAKE_PROGRAM=$OHOS_SDK_NATIVE_DIR/build-tools/cmake/bin/ninja \
    -DCMAKE_LIBRARY_OUTPUT_DIRECTORY=$BUILD_LIBRARY_DIRECTORY \
    -DIMPORT_HOST_COMPILERS=$BUILD_HERMESC_DIR/ImportHostCompilers.cmake \
    -DJSI_DIR=$JSI_DIR \
    -DHERMES_IS_ANDROID=True \
    -DHERMES_SLOW_DEBUG=False \
    -DHERMES_BUILD_SHARED_JSI=True \
    -DHERMES_RELEASE_VERSION="$HERMES_RELEASE_VERSION" \
    -DHERMES_ENABLE_INTL=False \
    -DHERMES_ENABLE_DEBUGGER=True \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=On \
    -DHERMES_ENABLE_TEST_SUITE=False \
    -DHERMES_UNICODE_LITE=True \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS_RELEASE="-O3 -DNDEBUG" \
    -DCMAKE_CXX_FLAGS_RELEASE="-O3 -DNDEBUG" \
    -DCMAKE_SHARED_LINKER_FLAGS_RELEASE="-Wl,--strip-debug"

  $OHOS_SDK_NATIVE_DIR/build-tools/cmake/bin/ninja \
    -C \
    $BUILD_TARGET_DIRECTORY \
    hermesvm
done

for ARCHITECTURE in "${ARCHITECTURES[@]}"; do
  mkdir -p "$THIRD_PARTY_DIR/prebuilt/$ARCHITECTURE"
  if [ "$HERMES_V1_ENABLED" = "true" ]; then
    echo "Copying $OUTPUT_DIR/${ARCHITECTURE}-lib/libhermesvm.so to $THIRD_PARTY_DIR/prebuilt/$ARCHITECTURE/libhermesvm.so"
    cp -f "$OUTPUT_DIR/${ARCHITECTURE}-lib/libhermesvm.so" "$THIRD_PARTY_DIR/prebuilt/$ARCHITECTURE/libhermesvm.so"
  else
    echo "Copying $OUTPUT_DIR/${ARCHITECTURE}-output/lib/libhermesvm.so to $THIRD_PARTY_DIR/prebuilt/$ARCHITECTURE/libhermesvm.so"
    cp -f "$OUTPUT_DIR/${ARCHITECTURE}-output/lib/libhermesvm.so" "$THIRD_PARTY_DIR/prebuilt/$ARCHITECTURE/libhermesvm.so"
  fi
done
