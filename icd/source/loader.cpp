#include <cstring>

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>
#include <vulkan/vk_icd.h>
#include <vulkan/vulkan.h>

#include "icd.h"

extern "C" {

VKAPI_ATTR VkResult VKAPI_CALL
vk_icdNegotiateLoaderICDInterfaceVersion(uint32_t* pSupportedVersion) {
    spdlog::info("vk_icdNegotiateLoaderICDInterfaceVersion called out_ptr={}",
                 static_cast<const void*>(pSupportedVersion));
    if (!pSupportedVersion) {
        spdlog::error(
            "vk_icdNegotiateLoaderICDInterfaceVersion called with null pSupportedVersion");
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    uint32_t loader_version = *pSupportedVersion;
    uint32_t icd_max_version = CURRENT_LOADER_ICD_INTERFACE_VERSION;

    // Return the minimum of the two versions
    *pSupportedVersion = (loader_version < icd_max_version) ? loader_version : icd_max_version;

    spdlog::info("Negotiated ICD interface version: loader={}, icd_max={}, negotiated={}",
                 loader_version, icd_max_version, *pSupportedVersion);

    return VK_SUCCESS;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance instance,
                                                                   const char* pName) {
    spdlog::info("vk_icdGetInstanceProcAddr instance={} name='{}'",
                 static_cast<const void*>(instance), (pName ? pName : "(null)"));
    if (!pName) {
        spdlog::error("vk_icdGetInstanceProcAddr called with null pName");
        return nullptr;
    }

    if (strcmp(pName, "vk_icdGetPhysicalDeviceProcAddr") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(&vk_icdGetPhysicalDeviceProcAddr);
    }

    auto function = icd::instance().get_function_registry().get_function(pName);
    if (!function) {
        spdlog::warn("vk_icdGetInstanceProcAddr: function '{}' not found", pName);
        return nullptr;
    }

    spdlog::info("vk_icdGetInstanceProcAddr: function '{}' found", pName);
    return function;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetPhysicalDeviceProcAddr(VkInstance instance,
                                                                         const char* pName) {
    spdlog::info("vk_icdGetPhysicalDeviceProcAddr instance={} name='{}'",
                 static_cast<const void*>(instance), (pName ? pName : "(null)"));

    if (!pName) {
        spdlog::error("vk_icdGetPhysicalDeviceProcAddr called with null pName");
        return nullptr;
    }

    auto function = icd::instance().get_function_registry().get_function(pName);
    if (!function) {
        spdlog::warn("vk_icdGetPhysicalDeviceProcAddr: function '{}' not found", pName);
        return nullptr;
    }

    spdlog::info("vk_icdGetPhysicalDeviceProcAddr: function '{}' found", pName);
    return function;
}

} // extern "C"