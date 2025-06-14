# Description

A demo project with multiple JSBundles and RNInstances.

## Directory Structure

```md
MutilBundleSample
├── FlightRN Frontend project for the flight module
├── HotelRN Frontend project for the hotel module
├── NativeProject OpenHarmony project
└── README.md
```

## Usage

1. Run **npm i** in `FlightRN` to install dependencies and run **npm run dev:all** to generate JS bundle for this module.
2. Run **npm i** in `HotelRN` to install dependencies and run **npm run dev:all** to generate JS bundle for this module.
3. In `NativeProject/entry` directory, run **ohpm i** to install dependencies.
4. Open `NativeProject` in DevEco Studio and run **Sync and Refresh Project**.
5. Click File > Project Structure > Signing Configs, log in and create signing config.
6. Click **run** in the upper right corner to start the project.

## Result


| ![Screenshot_home](./screenshots/Screenshot_home.jpeg) | ![Screenshot_hotel](./screenshots/Screenshot_hotel.jpeg) | ![Screenshot_flight](./screenshots/Screenshot_flight.jpeg) |
| :----------------------------------------------------: | :------------------------------------------------------: | :--------------------------------------------------------: |
|                       Home Page                        |                        Hotel Page                        |                        Flight Page                         |
