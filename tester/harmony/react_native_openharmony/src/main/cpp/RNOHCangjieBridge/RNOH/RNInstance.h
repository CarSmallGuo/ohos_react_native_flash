#pragma once

#include <string>
#include <unordered_map>
#include <mutex>
#include "napi/native_api.h"

// Global variables for RN instance management
extern std::mutex RN_INSTANCE_BY_ID_MTX;
extern std::unordered_map<std::string, napi_ref> RN_INSTANCE_BY_ID;

/**
 * @brief Get RN instance by ID
 * @param rnInstanceId The ID of the RN instance
 * @return napi_ref The reference to the RN instance, or nullptr if not found
 */
napi_ref maybeGetInstanceById(const std::string& rnInstanceId);

/**
 * @brief Update image source map for the given RN instance
 * @param env The NAPI environment
 * @param rnInstanceId The ID of the RN instance
 * @param imageSourceMap The image source map to update
 */
void CJ_UpdateImageSourceMap(napi_env env, const std::string& rnInstanceId, const std::string& imageSourceMap);