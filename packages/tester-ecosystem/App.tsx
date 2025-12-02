import React, {useRef, useState} from 'react';
import { View,Text,StyleSheet} from 'react-native';
import ImageResizer from '@bam.tech/react-native-image-resizer';
import type {
  ResizeMode,
  Response,
} from '@bam.tech/react-native-image-resizer';
import JPush from 'jpush-react-native';
import Alipay from "react-native-alipay";
import Geolocation from "@react-native-community/geolocation";
// import {MapView, Circle, Polygon, Polyline, Marker, LatLng,CameraPosition} from 'react-native-amap3d';
// import { Player, Recorder, MediaStates } from '@react-native-community/audio-toolkit';
import BackgroundFetch from "react-native-background-fetch";
// import { MapApp, Location, BaiduMapManager, Overlay } from 'react-native-baidu-map';
import bindingx from "@react-native-oh-tpl/react-native-bindingx";
import {
  BleErrorCode,
  BleManager,
  Device,
  Service,
  Descriptor,
  type DeviceId,
  type UUID,
  type Characteristic,
} from 'react-native-ble-plx';
import BootSplash from "react-native-bootsplash";
import { BarChart } from "react-native-charts-wrapper";
import {
    Achromatomaly,
    Achromatopsia,
    Brightness
} from 'react-native-color-matrix-image-filters';
import CheckBox from "@react-native-community/checkbox";
import NetInfo, { useNetInfo } from "@react-native-community/netinfo";
import PushNotification from "@react-native-community/push-notification-ios";
import Slider from "@react-native-community/slider"
import CompassHeading from "react-native-compass-heading";
import Contacts from "react-native-contacts";
import CookieManager from "@react-native-cookies/cookies";
import {  
  CustomTextInput,  
  register,  
  insertText,  
  backSpace,  
} from 'react-native-custom-keyboard';
import DeviceInfo from 'react-native-device-info';
import { setJSExceptionHandler, getJSExceptionHandler } from "react-native-exception-handler";
import { Dirs, FileSystem } from 'react-native-file-access';
import FileViewer from "react-native-file-viewer";
import "react-native-get-random-values";
// import ReactNativeIdfaAaid, {AdvertisingInfoResponse} from 'react-native-idfa-aaid';
import ImageCapInset from 'react-native-image-capinsets-next';
import ImagePicker from 'react-native-image-crop-picker';
import { openPicker } from 'react-native-image-crop-picker';
import ImageRotate from 'react-native-image-rotate';
import {InAppBrowser} from 'react-native-inappbrowser-reborn'



import KeepAwake , { activateKeepAwake,deactivateKeepAwake,useKeepAwake} from 'react-native-keep-awake'

import { ReactNativeLanguageDetector } from "react-native-localization-settings";
// import {MMKVLoader, create} from 'react-native-mmkv-storage';
import NfcManager, {NfcTech} from 'react-native-nfc-manager';
import {
  OrientationLocker,
  PORTRAIT,
  LANDSCAPE,
  useOrientationChange,
  useDeviceOrientationChange,
  useLockListener,
} from 'react-native-orientation-locker';
import PagerView from "react-native-pager-view";
import RNPrint from 'react-native-print';
// import Animated, { useSharedValue, withSpring } from "react-native-reanimated";
import {
  SafeAreaProvider,
  SafeAreaView,
  initialWindowMetrics,
} from "react-native-safe-area-context";
import RNScreenshotPrevent, {
  addListener,
} from "react-native-screenshot-prevent";
// import { generateSecureRandom } from 'react-native-securerandom';
// import SInfo from 'react-native-sensitive-info';
import RNShake from 'react-native-shake';
import {
  SharedElement,
  SharedElementTransition,
  nodeFromRef,
} from 'react-native-shared-element';
import SoundPlayer from 'react-native-sound-player';
import Spinkit from 'react-native-spinkit';
import SQLite from 'react-native-sqlite-storage';
import { LinearTextGradient } from 'react-native-text-gradient';
import RTNTextSize, { TSFontSpecs, TSFontInfo } from 'react-native-text-size'


import RNThumbnail from 'react-native-thumbnail';
import TrackPlayer from 'react-native-track-player';
import dgram from 'react-native-udp';
import UserAgent from 'react-native-user-agent';
import PDFView from "react-native-view-pdf";
import { Camera, useCameraDevice, useCameraFormat, useCameraPermission } from 'react-native-vision-camera';
import { getApiVersion, registerApp, openWXApp, sendAuthRequest, shareText } from 'react-native-wechat-lib';
import { pathParameters, zip, unzip, zipWithPassword, unzipWithPassword, subscribe, creteFile, isPasswordProtected, unzipAssets, getUncompressedSize } from 'react-native-zip-archive';
import Toast from '@remobile/react-native-toast';
import { FlashList } from "@shopify/flash-list";
import {
    ToastOptions,
    toast
} from '@baronha/ting';
import { resolveColor, resolveColorSync } from "@klarna/platform-colors";
import {Mixpanel} from 'mixpanel-react-native';
import {
    open,
    type DB,
    Scalar,
    HARMONY_DATABASE_PATH
} from '@op-engineering/op-sqlite';
import {
    Geolocation, setInterval, addLocationListener, setAllowsBackgroundLocationUpdates,
    setGeoLanguage, setDistanceFilter, setDesiredAccuracy, init, setNeedAddress, start,
    stop, setLocationTimeout, setOnceLocation, GeoLanguage
} from "react-native-amap-geolocation";
import AudioRecorderPlayer, {
    AVEncoderAudioQualityIOSType,
    AVEncodingOption,
    AudioEncoderAndroidType,
    AudioSourceAndroidType,
    OutputFormatAndroidType,
    AudioMimeHarmonyType,
    AudioFormatHarmonyType,
    AudioSourceHarmonyType,
    AudioSet
} from 'react-native-audio-recorder-player'; 
import { AudioRecorder, AudioUtils } from 'react-native-audio';
import BackgroundTimer from "react-native-background-timer";
import { StatusBar } from "react-native-bars";
// import ReactNativeBleManager from 'react-native-ble-manager';
import { Peripheral } from 'react-native-ble-manager';
import { Blurhash } from 'react-native-blurhash';
// import RNCalendarEvents from 'react-native-calendar-events';
import CardView from 'react-native-cardview';
import Clipboard from "@react-native-clipboard/clipboard";
// import CodePush from 'react-native-code-push';
import {
  BlurView,
  BlurViewProps,
} from '@react-native-community/blur';
import DateTimePicker from '@react-native-community/datetimepicker';
// import { ProgressBar } from '@react-native-community/progress-bar-android';
import { ProgressView } from "@react-native-community/progress-view";
import ToolbarAndroid from "@react-native-community/toolbar-android";
import ContextMenu from "react-native-context-menu-view";
import DefaultPreference from 'react-native-default-preference';
import {
  getEmailClients,
  openInbox,
  openComposer,
} from "react-native-email-link";
import  RNExitApp  from "react-native-exit-app"
import FileSelector from 'react-native-file-selector';
import {
  GestureHandlerRootView,
  PanGestureHandler,
} from "react-native-gesture-handler";
import ReactNativeHapticFeedback from "react-native-haptic-feedback"

import IdleTimerManager from 'react-native-idle-timer';
import ImageEditor from "@react-native-community/image-editor";
import { launchImageLibrary } from 'react-native-image-picker';
import InCallManager from 'react-native-incall-manager';
import { KeyboardAvoidingView, KeyboardProvider } from "react-native-keyboard-controller";
import LinearGradient from "react-native-linear-gradient";
import Localize from 'react-native-localization';
import Mailer from "react-native-mail";
import MaskedView from '@react-native-masked-view/masked-view';
import MlkitOcr, { MlkitOcrResult } from 'react-native-mlkit-ocr';
import {NetworkInfo} from 'react-native-network-info';
import Orientation from 'react-native-orientation';
import Pdf from "react-native-pdf";
// import {QRreader} from 'react-native-qr-decode-image-camera';
import { randomBytes } from 'react-native-randombytes';
import RNRestart from 'react-native-restart';
import SearchBar from 'react-native-search-bar';
import NativeSendIntent from 'react-native-send-intent'
// import  { convertAsync } from "react-native-video-cache";

import { accelerometer, gyroscope, magnetometer, barometer, orientation, gravity, setUpdateIntervalForType, setLogLevelForType } from 'react-native-sensors';
import RNShare,{ShareSheet} from 'react-native-share';
import SignatureCapture from 'react-native-signature-capture';
import Snackbar from "react-native-snackbar";
import Sound from "react-native-sound";
// import {getCookies, fetch, removeCookieByName} from 'react-native-ssl-pinning';
import { SelectedPhoto } from "react-native-syan-image-picker";
import TcpSocket from 'react-native-tcp-socket';
import TextInputMask, { mask, unmask, setMask } from 'react-native-text-input-mask'
import { multiply } from 'react-native-textinput-maxlength-fixed';
import switchTheme from 'react-native-theme-switch-animation';
import TouchID from 'react-native-touch-id';
import Tts from 'react-native-tts';
import {Colors, Typography, Spacings, ThemeManager, Card, Button} from 'react-native-ui-lib';
import VersionNumber from "react-native-version-number";
import RNCVideo from "react-native-video";
import {
  type OnPlaybackStateChangedData,
  OnSeekData,
} from 'react-native-video';
import ViewShot, { captureRef, captureScreen } from "react-native-view-shot";
import Voice, {
    SpeechRecognizedEvent,
    SpeechResultsEvent,
    SpeechErrorEvent,
} from '@react-native-voice/voice';
import { useRunOnJS, useWorklet } from "react-native-worklets-core";
import RNBugly from 'rn-bugly';

import { NativeBaseProvider } from "native-base";
import { appleAuthHarmony, AppleButton } from '@invertase/react-native-apple-authentication';
import {CameraApi, CameraType} from 'react-native-camera-kit';
import {
  CameraRoll
} from "@react-native-camera-roll/camera-roll";
import {
    FFmpegKit,
    FFmpegKitConfig,
    FFprobeSession,
    Level,
    LogRedirectionStrategy,
    SessionState
} from "ffmpeg-kit-react-native";
import FileUpload from 'react-native-fileupload';
import FingerprintScanner from 'react-native-fingerprint-scanner';
import {RNHole, RNHoleView, ERNHoleViewTimingFunction, IRNHoleViewAnimation} from "react-native-hole-view/src";
var httpBridge = require('react-native-http-bridge');
import { getColors } from 'react-native-image-colors';
import ImageSequence from 'react-native-image-sequence-2';
import Keys from 'react-native-keys';
import MJRefresh, { ScrollView } from "react-native-mjrefresh";
import performance,{PerformanceObserver,setResourceLoggingEnabled} from '@react-native-oh-tpl/react-native-performance';

import RTNPermissions, { Permission } from "@react-native-oh-tpl/react-native-permissions";
import { Picker } from "@react-native-oh-tpl/picker";
import { byteLength, btoa, atob, toByteArray, fromByteArray, getNative, trimBase64Padding, shim } from '@react-native-oh-tpl/react-native-quick-base64';
import { Canvas, Group } from "@shopify/react-native-skia";
import {
  SmartRefreshControl,
  AnyHeader,
} from "react-native-smartrefreshlayout";
import { SplashScreenView } from '@react-native-ohos/react-native-splash-screen/src/main/ets/SplashScreenView';

import Svg, { Path } from "react-native-svg";
import {
    setThemePreference,
    SystemBars,
    ThemePreference,
    useThemePreference,
} from '@vonovak/react-native-theme-control';
// import { Realm, RealmProvider, useRealm, useQuery } from '@realm/react';

function App() {
  return (
    <View style={{flex: 1, justifyContent: 'center', alignItems: 'center'}}>
      <Text>Hello from RNOH</Text>
    </View>
  );
}

export default App;
