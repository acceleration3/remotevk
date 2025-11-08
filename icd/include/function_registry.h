#pragma once

#include <string_view>
#include <unordered_map>

#include <vulkan/vulkan.h>

class function_registry {
public:
    function_registry() = default;
    ~function_registry() = default;

    void register_function(std::string_view name, PFN_vkVoidFunction function);
    PFN_vkVoidFunction get_function(std::string_view name);

private:
    std::unordered_map<std::string_view, PFN_vkVoidFunction> m_functions;
};