

interface DeviceState {
    deviceRange: DeviceRange;
}

type DeviceRange = 'SM' | 'MD' | 'LG' | 'UNKNOWN';
const RANGE_SM = { min: 320, max: 600 };
const RANGE_MD = { min: 600, max: 840 };
const RANGE_LG = { min: 840 };
export function getDeviceRange(width: number): DeviceRange {
    if (width >= RANGE_SM.min && width < RANGE_SM.max) {
        return 'SM';
    } else if (width >= RANGE_MD.min && width < RANGE_MD.max) {
        return 'MD';
    } else if (width >= RANGE_LG.min) {
        return 'LG';
    } else {
        return 'UNKNOWN';
    }
};

export { type DeviceState };