#include "RNInstance.h"
#include "folly/dynamic.h"
#include "folly/json.h"
#include "RNOH/RNOHError.h"
#include "RNOH/ArkTSMessage.h"

// Global variables for RN instance management
std::mutex RN_INSTANCE_BY_ID_MTX;
std::unordered_map<std::string, napi_ref> RN_INSTANCE_BY_ID;

napi_ref maybeGetInstanceById(const std::string& rnInstanceId) {
    std::lock_guard<std::mutex> lock(RN_INSTANCE_BY_ID_MTX);
    auto it = RN_INSTANCE_BY_ID.find(rnInstanceId);
    if (it != RN_INSTANCE_BY_ID.end()) {
        return it->second;
    }
    return nullptr;
}

void CJ_UpdateImageSourceMap(napi_env env, const std::string& rnInstanceId, const std::string& imageSourceMap) {
    auto instanceRef = maybeGetInstanceById(rnInstanceId);
    if (!instanceRef) {
        throw RNOHError("RNInstance not found for ID: " + rnInstanceId);
    }
    
    napi_value instance;
    napi_get_reference_value(env, instanceRef, &instance);
    
    // Create message payload
    folly::dynamic payload = folly::dynamic::object;
    payload["imageSourceMap"] = imageSourceMap;
    
    // Create and send ArkTS message
    ArkTSMessage message;
    message.name = "UPDATE_IMAGE_SOURCE_MAP";
    message.params = payload;
    
    // Send message to the instance
    // Note: This assumes the instance has a method to handle ArkTS messages
    // Implementation may vary based on the actual RNOH architecture
}