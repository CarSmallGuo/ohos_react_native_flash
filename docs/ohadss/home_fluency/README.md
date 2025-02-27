# Introduction
This example demonstrates a common scenario in app development: a high-performance waterfall flow page, implemented using the RN framework. It leverages techniques like on-demand rendering and component reuse.

## Running Effect Screenshot
![](./RNHomeFluency/screenshots/home_fluency.gif)

Page Layout: The page consists of a top search bar, a functional area, and a waterfall layout. The waterfall layout contains live video cards, image cards, and video cards.

**Operation Process:**

1. Ensure the phone is successfully connected to the network;
2. Perform a pull-down refresh operation: trigger a network request, display a loading animation, and once the data is loaded, hide the loading animation and refresh the page content;
3. Perform a pull-up to load more operation: trigger a network request, display a loading animation, and once the data is loaded, hide the loading animation and display more card content;
4. In the waterfall layout, if there is a complete live video card, it will automatically start playing;
5. When clicking the bottom Home Tab, the page will automatically scroll back to the top.

## Scene Implementation
For a detailed implementation, please refer to [High-Performance Waterfall Flow Page with RN Framework](https://developer.huawei.com/consumer/cn/forum/topic/0202160237461682658).

# Project Directory

```
home-fluency
├── RNHomeFluency   Frontend Project
└── HomeFluency     Native Project
```

# Installation Guide
1. Replace the version of @rnoh/react-native-openharmony in RNHomeFluency/package.json, HomeFluency/oh-package.json5, and HomeFluency/entry/oh-package.json5 (Optional: Upgrade the version).
2. In `RNHomeFluency`, run **npm i --force** to install dependencies, then run **npm run dev** to generate the bundle file, and **npm start** to start the Metro service;
3. Open `HomeFluency` in DevEco Studio, execute **Sync and Refresh Project**, and copy and replace `RNHomeFluency/HomeFluency/entry` into `HomeFluency/entry`;
4. Return to DevEco Studio, click the **run** button on the top right to start the project;
5. If the Metro service is running, you will also need to execute `hdc rport tcp:8081 tcp:8081` to forward port 8081, and then reopen the app on the device.