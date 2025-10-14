/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <cstddef>
#include <ffrt/fiber.h>
#include <dlfcn.h>
#include <mutex>
#include <glog/logging.h>

namespace ffrt {

class FFRTFiberLoader {
public:
    using ffrt_fiber_init_t = int (*)(ffrt_fiber_t *, void (*)(void *), void *, void *, size_t);
    using ffrt_fiber_switch_t = void (*)(ffrt_fiber_t *, ffrt_fiber_t *);

    static bool init() {
        std::call_once(init_flag, []() {
            ffrt_ndk_handle = dlopen("libffrt.z.so", RTLD_LAZY);
            if (!ffrt_ndk_handle) {
                LOG(ERROR) << "Failed to load libffrt.z.so: " << dlerror();
                return;
            }

            auto init_func = reinterpret_cast<decltype(ffrt_fiber_init)>(dlsym(ffrt_ndk_handle, "ffrt_fiber_init"));
            if (!init_func) {
                LOG(ERROR) << "Failed to get ffrt_fiber_init: " << dlerror();
                dlclose(ffrt_ndk_handle);
                ffrt_ndk_handle = nullptr;
                return;
            }

            auto switch_func = reinterpret_cast<decltype(ffrt_fiber_switch)>(dlsym(ffrt_ndk_handle, "ffrt_fiber_switch"));
            if (!switch_func) {
                LOG(ERROR) << "Failed to get ffrt_fiber_switch: " << dlerror();
                dlclose(ffrt_ndk_handle);
                ffrt_ndk_handle = nullptr;
                return;
            }

            ffrt_fiber_init = init_func;
            ffrt_fiber_switch = switch_func;
            initialized.store(true, std::memory_order_release);
        });

        return initialized.load(std::memory_order_acquire);
    }

    static void cleanup() {
        if (ffrt_ndk_handle) {
            dlclose(ffrt_ndk_handle);
            ffrt_ndk_handle = nullptr;
            ffrt_fiber_init = nullptr;
            ffrt_fiber_switch = nullptr;
            initialized.store(false, std::memory_order_release);
        }
    }

    static bool isAvailable() {
        return initialized.load(std::memory_order_acquire) && ffrt_fiber_init != nullptr &&
               ffrt_fiber_switch != nullptr;
    }

    static ffrt_fiber_init_t getFiberInitFunction() {
        if (!isAvailable() && !init()) {
            return nullptr;
        }
        return ffrt_fiber_init;
    }

    static ffrt_fiber_switch_t getFiberSwitchFunction() {
        if (!isAvailable() && !init()) {
            return nullptr;
        }
        return ffrt_fiber_switch;
    }

private:
    inline static void *ffrt_ndk_handle = nullptr;
    inline static ffrt_fiber_init_t ffrt_fiber_init = nullptr;
    inline static ffrt_fiber_switch_t ffrt_fiber_switch = nullptr;
    inline static std::atomic<bool> initialized = false;
    inline static std::once_flag init_flag;
};

} // namespace ffrt