import {
  MetroJSBundleProvider,
  RNApp,
  RNOHErrorDialog,
  RNOHLogger,
  TraceJSBundleProviderDecorator,
  RNOHCoreContext,
  ComponentBuilderContext
} from '@rnoh/react-native-openharmony';
import { getRNOHPackages } from '../PackageProvider';
import {
  BarCharts,
  LineCharts,
  HorizontalBarCharts,
  BubbleCharts,
  PieCharts,
  RadarCharts,
  ScatterCharts,
  CandleStickCharts,
  CombinedCharts,
} from "@react-native-oh-tpl/react-native-charts-wrapper";


import {
  A_MAP_CIRCLE_VIEW_TYPE,
  A_MAP_MARKER_TYPE,
  A_MAP_POLYGON_TYPE,
  A_MAP_POLYLINE_TYPE,
  AMapCircle,
  AMapMarker,
  AMapPolygon,
  AMapPolyline,
  AMapView,
  GOADE_MAP_VIEW_TYPE
} from "@react-native-oh-tpl/react-native-amap3d";
import {
  BAIDU_MAP_OVERLAY_CIRCLE_TYPE,
  BAIDU_MAP_OVERLAY_MARKER_TYPE,
  BAIDU_MAP_OVERLAY_POLYGON_TYPE,
  BAIDU_MAP_OVERLAY_POLYLINE_TYPE,
  BAIDU_MAP_OVERLAY_TEXT_TYPE,
  BAIDU_MAP_VIEW_TYPE,
  BaiduMapOverlayCircle,
  BaiduMapOverlayPolygon,
  BaiduMapOverlayPolyline,
  BaiduMapOverlayText,
  BaiduMapOverlayMarker,
  BaiduMapView
} from '@react-native-oh-tpl/react-native-baidu-map';
import { RTNCameraKitView } from "@react-native-oh-tpl/react-native-camera-kit";
import { RNCCheckbox, CHECKBOX_TYPE } from "@react-native-ohos/checkbox";
import { RNCSlider, SLIDER_TYPE } from "@react-native-oh-tpl/slider";
import { IMAGE_CAP_INSETS, RNCImageCapInsets } from "@react-native-ohos/react-native-image-capinsets-next";
import { RNCSkiaDomView, SKIA_DOM_VIEW_TYPE } from '@react-native-ohos/react-native-skia';
import { SpinKitView } from "@react-native-oh-tpl/react-native-spinkit";
import { RNPDFView } from '@react-native-oh-tpl/react-native-view-pdf';
import { VisionCameraView } from "@react-native-ohos/react-native-vision-camera";
// import {  BlurView, BLUR_TYPE } from "@react-native-oh-tpl/blur";
import { RNDateTimePicker, DATETIME_PICKER_VIEW_TYPE } from "@react-native-oh-tpl/datetimepicker";
import { ProgressBarAndroid, PROGRESS_BAR_TYPE } from "@react-native-oh-tpl/progress-bar-android";
import { RNCProgressView, PROGRESS_VIEW_TYPE } from "@react-native-ohos/progress-view";
import { RNCToolbarAndroid} from 'rnoh-toolbar-android/src/main/ets/RNCToolbarAndroid';
import { RNImageSequence } from "@react-native-ohos/react-native-image-sequence-2";
import { RTNPdfView, PDF_VIEW_TYPE } from '@react-native-oh-tpl/react-native-pdf';
import { NativeScan } from "@react-native-oh-tpl/react-native-qr-decode-image-camera";
import { RNCSearchBar } from "@react-native-ohos/react-native-search-bar";
import { SignatureCaptureArkView } from '@react-native-ohos/react-native-signature-capture'
import { HighlighterView } from "@react-native-ohos/react-native-ui-lib";
import { RNCVideo, RNC_VIDEO_TYPE } from "@react-native-oh-tpl/react-native-video";
// import { ClipPath } from '@react-native-oh-tpl/react-native-clippathview';
import { RNDatePicker } from "@react-native-oh-tpl/react-native-date-picker";
import { RNCPicker, PICKER_TYPE } from "@react-native-oh-tpl/picker";
import { WebView, WEB_VIEW } from "@react-native-ohos/react-native-webview";
import { LottieAnimationView, LOTTIE_TYPE } from "@react-native-ohos/lottie-react-native";
import { AIRMap, AIR_MAP_TYPE, AIRMapMarker, AIR_MAP_MARKER_TYPE, AIRMapPolyline, AIR_MAP_POLYLINE_TYPE, AIRMapPolygon,
  AIR_MAP_POLYGON_TYPE, AIRMapCircle, AIR_MAP_CIRCLE_TYPE, AIR_MAP_CALLOUT_SUBVIEW_TYPE, AIR_MAP_CALLOUT_TYPE,
  AIRMapCallout,
  AIRMapCalloutSubview,
  Geojson,
  AIR_GEOJSON_TYPE,
  AIRMapUrlTile,
  AIR_URLTILE_TYPE,
  AIRMapWMSTile,
  AIR_WMSTILE_TYPE,
  AIR_OVERLAY_TYPE,
  AIRMapOverlay,
  AIR_MAP_CLUSTER_TYPE,
  AIRMapCluster,
} from "@react-native-oh-tpl/react-native-maps";

@Builder
export function buildCustomRNComponent(ctx: ComponentBuilderContext) {
  /**
   * NOTE: This approach of registering components is no longer recommended.
   * Libraries are expected to use RNOHPackage.ets and register components there.
   * If a library doesn't use RNOHPackage, then this approach needs to be used.
   */
  if (ctx.componentName === DATETIME_PICKER_VIEW_TYPE) {
    RNDateTimePicker({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === LottieAnimationView.NAME) {
    LottieAnimationView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === BarCharts.NAME) {
    BarCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    });
  } else if (ctx.componentName === LineCharts.NAME) {
    LineCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    });
  } else if (ctx.componentName === HorizontalBarCharts.NAME) {
    HorizontalBarCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    });
  } else if (ctx.componentName === BubbleCharts.NAME) {
    BubbleCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    });
  } else if (ctx.componentName === PieCharts.NAME) {
    PieCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    });
  } else if (ctx.componentName === RadarCharts.NAME) {
    RadarCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    });
  } else if (ctx.componentName === ScatterCharts.NAME) {
    ScatterCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    });
  } else if (ctx.componentName === CandleStickCharts.NAME) {
    CandleStickCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    });
  } else if (ctx.componentName === CombinedCharts.NAME) {
    CombinedCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    });
  } else if (ctx.componentName === GOADE_MAP_VIEW_TYPE) {
    AMapView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === A_MAP_CIRCLE_VIEW_TYPE) {
    AMapCircle({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === A_MAP_MARKER_TYPE) {
    AMapMarker({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === A_MAP_POLYGON_TYPE) {
    AMapPolygon({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === A_MAP_POLYLINE_TYPE) {
    AMapPolyline({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === BAIDU_MAP_VIEW_TYPE) {
    BaiduMapView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === BAIDU_MAP_OVERLAY_CIRCLE_TYPE) {
    BaiduMapOverlayCircle({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === BAIDU_MAP_OVERLAY_MARKER_TYPE) {
    BaiduMapOverlayMarker({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === BAIDU_MAP_OVERLAY_POLYGON_TYPE) {
    BaiduMapOverlayPolygon({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === BAIDU_MAP_OVERLAY_POLYLINE_TYPE) {
    BaiduMapOverlayPolyline({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === BAIDU_MAP_OVERLAY_TEXT_TYPE) {
    BaiduMapOverlayText({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === RTNCameraKitView.NAME) {
    RTNCameraKitView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === BarCharts.NAME) {
    BarCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === LineCharts.NAME) {
    LineCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === HorizontalBarCharts.NAME) {
    HorizontalBarCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === BubbleCharts.NAME) {
    BubbleCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === PieCharts.NAME) {
    PieCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === RadarCharts.NAME) {
    RadarCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === ScatterCharts.NAME) {
    ScatterCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === CandleStickCharts.NAME) {
    CandleStickCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === CombinedCharts.NAME) {
    CombinedCharts({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === CHECKBOX_TYPE) {
    RNCCheckbox({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === SLIDER_TYPE) {
    RNCSlider({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === IMAGE_CAP_INSETS) {
    RNCImageCapInsets({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === SKIA_DOM_VIEW_TYPE) {
    RNCSkiaDomView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === SpinKitView.NAME) {
    SpinKitView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === RNPDFView.NAME) {
    RNPDFView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === VisionCameraView.NAME) {
    VisionCameraView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === DATETIME_PICKER_VIEW_TYPE) {
    RNDateTimePicker({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === PROGRESS_BAR_TYPE){
    ProgressBarAndroid({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === PROGRESS_VIEW_TYPE) {
    RNCProgressView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === RNCToolbarAndroid.NAME) {
    RNCToolbarAndroid({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === RNImageSequence.NAME) {
    RNImageSequence({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === PDF_VIEW_TYPE) {
    RTNPdfView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === NativeScan.NAME) {
    NativeScan({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === RNCSearchBar.NAME) {
    RNCSearchBar({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === SignatureCaptureArkView.NAME) {
    SignatureCaptureArkView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === HighlighterView.NAME) {
    HighlighterView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === RNC_VIDEO_TYPE) {
    RNCVideo({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === RNDatePicker.NAME) {
    RNDatePicker({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === PICKER_TYPE) {
    RNCPicker({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === WEB_VIEW) {
    WebView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === LOTTIE_TYPE) {
    LottieAnimationView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  } else if (ctx.componentName === AIR_MAP_TYPE) {
    AIRMap({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_MAP_MARKER_TYPE) {
    AIRMapMarker({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_MAP_POLYLINE_TYPE) {
    AIRMapPolyline({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_MAP_POLYGON_TYPE) {
    AIRMapPolygon({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_MAP_CIRCLE_TYPE) {
    AIRMapCircle({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_MAP_CALLOUT_TYPE) {
    AIRMapCallout({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_MAP_CALLOUT_SUBVIEW_TYPE) {
    AIRMapCalloutSubview({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_MAP_CALLOUT_SUBVIEW_TYPE) {
    AIRMapCalloutSubview({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_GEOJSON_TYPE) {
    Geojson({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_URLTILE_TYPE) {
    AIRMapUrlTile({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_WMSTILE_TYPE) {
    AIRMapWMSTile({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_OVERLAY_TYPE) {
    AIRMapOverlay({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === AIR_MAP_CLUSTER_TYPE) {
    AIRMapCluster({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
    })
  } else if (ctx.componentName === SignatureCaptureArkView.NAME) {
    SignatureCaptureArkView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  }
}
const arkTsComponentNames: Array<string> = [
  LOTTIE_TYPE,
  A_MAP_CIRCLE_VIEW_TYPE,  A_MAP_MARKER_TYPE,  A_MAP_POLYGON_TYPE,  A_MAP_POLYLINE_TYPE,  GOADE_MAP_VIEW_TYPE,
  BAIDU_MAP_VIEW_TYPE, BAIDU_MAP_OVERLAY_CIRCLE_TYPE, BAIDU_MAP_OVERLAY_MARKER_TYPE, BAIDU_MAP_OVERLAY_POLYGON_TYPE, BAIDU_MAP_OVERLAY_POLYLINE_TYPE, BAIDU_MAP_OVERLAY_TEXT_TYPE,
  RTNCameraKitView.NAME,
  BarCharts.NAME, LineCharts.NAME, HorizontalBarCharts.NAME, BubbleCharts.NAME, PieCharts.NAME, RadarCharts.NAME, ScatterCharts.NAME, CandleStickCharts.NAME, CombinedCharts.NAME,
  CHECKBOX_TYPE,
  SLIDER_TYPE,
  IMAGE_CAP_INSETS,
  SKIA_DOM_VIEW_TYPE,
  SpinKitView.NAME,
  RNPDFView.NAME,
  VisionCameraView.NAME,
  // BLUR_TYPE,
  DATETIME_PICKER_VIEW_TYPE,
  PROGRESS_BAR_TYPE,
  PROGRESS_VIEW_TYPE,
  RNCToolbarAndroid.NAME,
  RNImageSequence.NAME,
  PDF_VIEW_TYPE,
  NativeScan.NAME,
  RNCSearchBar.NAME,
  SignatureCaptureArkView.NAME,
  HighlighterView.NAME,
  RNC_VIDEO_TYPE,
  RNDatePicker.NAME,
  PICKER_TYPE,
  WEB_VIEW,
  AIR_MAP_TYPE,
  AIR_MAP_MARKER_TYPE,
  AIR_MAP_POLYLINE_TYPE,
  AIR_MAP_POLYGON_TYPE,
  AIR_MAP_CIRCLE_TYPE,
  AIR_MAP_CALLOUT_TYPE,
  AIR_GEOJSON_TYPE,
  AIR_URLTILE_TYPE,
  AIR_WMSTILE_TYPE,
  AIR_OVERLAY_TYPE,
  AIR_MAP_CLUSTER_TYPE,
  SignatureCaptureArkView.NAME,
];
const wrappedCustomRNComponentBuilder = wrapBuilder(buildCustomRNComponent)

@Entry
@Component
struct Index {
  @StorageLink('RNOHCoreContext') private rnohCoreContext: RNOHCoreContext | undefined = undefined
  @State shouldShow: boolean = false
  private logger!: RNOHLogger

  aboutToAppear() {
    this.logger = this.rnohCoreContext!.logger.clone("Index")
    const stopTracing = this.logger.clone("aboutToAppear").startTracing()
    this.shouldShow = true
    stopTracing()
  }

  onBackPress(): boolean | undefined {
    this.rnohCoreContext!.dispatchBackPress()
    return true
  }

  build() {
    Column() {
      if (this.rnohCoreContext && this.shouldShow) {
        if (this.rnohCoreContext?.isDebugModeEnabled) {
          RNOHErrorDialog({ ctx: this.rnohCoreContext })
        }
        RNApp({
          rnInstanceConfig: {
            name: "app_name",
            createRNPackages: getRNOHPackages,
          },
          wrappedCustomRNComponentBuilder: wrappedCustomRNComponentBuilder,
          appKey: "app_name",
          jsBundleProvider: new TraceJSBundleProviderDecorator(
            MetroJSBundleProvider.fromServerIp("localhost", 8084),
            this.rnohCoreContext.logger),
        })
      }
    }
    .height('100%')
    .width('100%')
  }
}
