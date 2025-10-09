import { View } from "react-native";
import { BaseDrawerLayoutAndroidDelegate } from "./BaseDrawerLayoutAndroidDelegate";
import AndroidDrawerLayoutNativeComponent from "../AndroidDrawerLayoutNativeComponent";
import StyleSheet from "../../../StyleSheet/StyleSheet";
import { StatusBar } from "../../StatusBar/StatusBar";
import React from "react";

export default class DrawerLayoutAndroidDelegate extends BaseDrawerLayoutAndroidDelegate {
  renderNativeComponent(): React.ReactNode {
    const propsFromCtx = this.ctx.getProps();
    const {
      drawerBackgroundColor = "white",
      onDrawerStateChanged,
      renderNavigationView,
      onDrawerOpen,
      onDrawerClose,
      ...props
    } = propsFromCtx;

    const drawStatusBar = propsFromCtx.statusBarBackgroundColor != null;
    const drawerViewWrapper = (
      <DrawerLayoutChildWrapperView
        style={[
          styles.drawerSubview,
          {
            width: propsFromCtx.drawerWidth,
            backgroundColor: drawerBackgroundColor,
          },
        ]}
        pointerEvents={this.state.drawerOpened ? "auto" : "none"}
        postTouches={true}
        collapsable={false}
      >
        {renderNavigationView()}
        {drawStatusBar && <View style={styles.drawerStatusBar} />}
      </DrawerLayoutChildWrapperView>
    );
    const childrenWrapper = (
      <DrawerLayoutChildWrapperView
        style={styles.mainSubview}
        collapsable={false}
      >
        {drawStatusBar && (
          <StatusBar
            translucent
            backgroundColor={propsFromCtx.statusBarBackgroundColor}
          />
        )}
        {drawStatusBar && (
          <View
            style={[
              styles.statusBar,
              { backgroundColor: propsFromCtx.statusBarBackgroundColor },
            ]}
          />
        )}
        {propsFromCtx.children}
      </DrawerLayoutChildWrapperView>
    );
    //RNOH patch: reorder the drawer and children wrappers to conform to ArkUI's sidebarcontainer
    return (
      <AndroidDrawerLayoutNativeComponent
        {...props}
        ref={this._nativeRef}
        drawerBackgroundColor={drawerBackgroundColor}
        drawerWidth={propsFromCtx.drawerWidth}
        drawerPosition={propsFromCtx.drawerPosition}
        drawerLockMode={propsFromCtx.drawerLockMode}
        style={[styles.base, propsFromCtx.style]}
        onDrawerSlide={this._onDrawerSlide}
        onDrawerOpen={this._onDrawerOpen}
        onDrawerClose={this._onDrawerClose}
        onDrawerStateChanged={this._onDrawerStateChanged}
      >
        {drawerViewWrapper}
        {childrenWrapper}
      </AndroidDrawerLayoutNativeComponent>
    );
  }
}

const styles = StyleSheet.create({
  base: {
    flex: 1,
    elevation: 16,
  },
  mainSubview: {
    position: "absolute",
    top: 0,
    left: 0,
    right: 0,
    bottom: 0,
  },
  drawerSubview: {
    position: "absolute",
    top: 0,
    bottom: 0,
  },
  statusBar: {
    height: StatusBar.currentHeight,
  },
  drawerStatusBar: {
    position: "absolute",
    top: 0,
    left: 0,
    right: 0,
    height: StatusBar.currentHeight,
    backgroundColor: "rgba(0, 0, 0, 0.251)",
  },
});
