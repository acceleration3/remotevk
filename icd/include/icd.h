#pragma once

#include <vulkan/vulkan.h>

#include "transport.h"

#include "function_registry.h"

class icd {
public:
    icd();
    ~icd();

    static icd& instance() {
        static icd instance;
        return instance;
    }

    function_registry& get_function_registry() {
        return m_function_registry;
    }

    transport& get_transport() {
        return m_transport;
    }

private:
    transport m_transport;
    function_registry m_function_registry;
};