# React Native for OpenHarmony SDK Version Compatibility Guide

## Overview

This project supports multiple targetSdkVersion configurations. Different React Native features and capabilities are available depending on the SDK version. To ensure application compatibility and complete functionality, please select the appropriate SDK version configuration based on your project requirements.

## Version Configuration Recommendations

### New Projects

For newly created projects, it is recommended to use the following configuration to get the latest features and best performance:

```json5
{
  "compatibleSdkVersion": "5.0.0(12)",
  "targetSdkVersion": "6.0.0(20)"
}
```

**Description:**
- `compatibleSdkVersion`: The minimum SDK version that the application is compatible with. Setting it to 5.0.0(12) ensures the application runs on devices with API 12 and above.
- `targetSdkVersion`: The target SDK version for the application. Setting it to 6.0.0(20) allows you to use the latest API features.
