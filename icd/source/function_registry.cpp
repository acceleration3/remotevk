#include "function_registry.h"

#include <spdlog/spdlog.h>

void function_registry::register_function(std::string_view name, PFN_vkVoidFunction function) {
    if (m_functions.find(name) != m_functions.end()) {
        spdlog::error("Function '{}' already registered", name);
        return;
    }
    m_functions.emplace(name, function);
}

PFN_vkVoidFunction function_registry::get_function(std::string_view name) {
    auto it = m_functions.find(name);
    if (it == m_functions.end()) {
        spdlog::error("Function '{}' not found", name);
        return nullptr;
    }
    return it->second;
}