# React Native for OpenHarmony (RNOH)

Welcome to the React Native for OpenHarmony documentation.

## start

### Precondition

#### Installed HarmonyOS NEXT emulator or real machine
This project requires testing on HarmonyOS NEXT.

#### Huawei Developer Account
When running the application, a Huawei developer account is required for signature.

#### DevEco Studio
From [official website]（ https://developer.huawei.com/consumer/cn/deveco-studio/ ）Download and install the latest version of DevEco Studio.

### startup project

1. Pull project https://gitcode.com/openharmony-sig/ohos_react_native/ Switch to 0.77.1-rc.1-ohos branch
1. Run pnpm init ws and pnpm dev in the root directory
1. Set the value of the environment variable 'RNOH_C_API_SARCH' to '1'`
1. Open the 'tester/Harry' project in DevEco Studio and wait for background synchronization to complete.
1. Connected Device
1. Click on File>Project Structure>Signing Config, log in and complete the signature.
1. Select 'entry' (top right corner).
1. Click the 'Run entry' button (top right corner) to run the project

**describe：** The tester project is mainly used for developing various use case scenarios for self testing. If there are any problems encountered while running the test cases in the tester, they can be consulted by raising issues.