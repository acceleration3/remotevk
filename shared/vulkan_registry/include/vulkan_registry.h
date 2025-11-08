#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <pugixml.hpp>

namespace vulkan_registry {

// Platform information
struct platform {
    std::string name;    // Platform name (e.g., "xlib", "win32")
    std::string protect; // Protection macro (e.g., "VK_USE_PLATFORM_XLIB_KHR")
    std::string comment; // Optional comment
};

// Command parameter information
struct command_parameter {
    std::string type;        // Parameter type (e.g., "VkInstance", "const VkInstanceCreateInfo*")
    std::string name;        // Parameter name (e.g., "instance", "pCreateInfo")
    bool optional = false;   // Whether parameter is optional
    bool externsync = false; // Whether parameter has external synchronization requirements
    std::string len;         // Length attribute (e.g., "pPhysicalDeviceCount")
    bool noautovalidity = false; // Whether automatic validity checks are disabled
    std::string selector;        // Selector attribute for conditional parameters
    std::string selectoroffset;  // Selector offset attribute
    std::string stride;          // Stride attribute for array parameters
};

// Vulkan command definition
struct command {
    std::string name;                       // Command name (e.g., "vkCreateInstance")
    std::string return_type;                // Return type (e.g., "VkResult", "void")
    std::vector<command_parameter> params;  // Command parameters
    std::vector<std::string> success_codes; // Success return codes
    std::vector<std::string> error_codes;   // Error return codes
    std::vector<std::string>
        export_apis; // APIs that export this command (e.g., "vulkan", "vulkansc")
    std::vector<std::string> implicit_extern_sync; // Implicit external synchronization parameters
    std::vector<std::string> api;                  // API filter (e.g., {"vulkan"}, {"vulkansc"})
    bool allownoqueues = false;                    // Whether command allows no queues
};

// Feature requirement (nested within features)
struct feature_requirement {
    std::string name;        // Feature name (e.g., "robustBufferAccess")
    std::string struct_name; // Associated struct (e.g., "VkPhysicalDeviceFeatures") - from "struct"
                             // attribute
    std::string
        depends; // Dependency condition (e.g.,
                 // "VkPhysicalDevice16BitStorageFeatures::uniformAndStorageBuffer16BitAccess")
};

// Feature definition
struct feature {
    std::string name;              // Feature name (e.g., "VK_VERSION_1_0")
    std::string number;            // Version number (e.g., "1.0")
    std::vector<std::string> apis; // Supported APIs (e.g., {"vulkan", "vulkansc"})
    std::string depends;           // Dependency on another feature (e.g., "VK_VERSION_1_0")
    std::string comment;           // Optional comment
    std::vector<std::string> required_types;            // Required types
    std::vector<std::string> required_enums;            // Required enums
    std::vector<std::string> required_commands;         // Required commands
    std::vector<feature_requirement> required_features; // Required nested features
};

// Extension requirement (nested within extensions)
struct extension_requirement {
    std::vector<std::string> types;    // Required types
    std::vector<std::string> enums;    // Required enums
    std::vector<std::string> commands; // Required commands
    std::string depends;               // Dependency condition (e.g., "VK_VERSION_1_1")
    std::string comment;               // Optional comment
    std::vector<std::string> api;      // API filter
    std::string profile;               // Profile filter
    std::string extension;             // Extension filter
    std::string feature;               // Feature filter
};

// Extension definition
struct extension {
    std::string name;                        // Extension name (e.g., "VK_KHR_surface")
    int number;                              // Extension number (e.g., 1)
    std::string type;                        // Extension type ("instance" or "device")
    std::string author;                      // Author tag (e.g., "KHR")
    std::string contact;                     // Contact information
    std::vector<std::string> supported_apis; // Supported APIs (e.g., {"vulkan", "vulkansc"})
    std::vector<std::string> ratified_apis;  // Ratified APIs
    std::string depends;     // Dependency on other extensions (e.g., "VK_KHR_surface")
    bool nofeatures = false; // Whether extension has no features
    std::vector<extension_requirement> requirements; // Extension requirements
    std::string platform;                            // Platform requirement (e.g., "xlib", "win32")
    std::string deprecatedby;                        // Extension that deprecated this one
    std::string promotedto;                          // Feature/extension this was promoted to
    std::string specialuse;                          // Special use case (e.g., "debugging")
};

// Struct/union member information
struct struct_member {
    std::string type;        // Member type (e.g., "VkStructureType", "int32_t")
    std::string name;        // Member name (e.g., "sType", "x")
    bool optional = false;   // Whether member is optional
    bool externsync = false; // Whether member has external synchronization requirements
    std::string len;         // Length attribute (e.g., "pPhysicalDeviceCount", "null-terminated")
    bool noautovalidity = false; // Whether automatic validity checks are disabled
    std::string values;          // Values attribute (e.g., "VK_STRUCTURE_TYPE_APPLICATION_INFO")
    std::string limittype;       // Limit type attribute (e.g., "noauto", "struct")
    std::string selector;        // Selector attribute for conditional members
    std::string selectoroffset;  // Selector offset attribute
    std::string stride;          // Stride attribute for array members
    std::string comment;         // Optional comment
    std::string altlen;          // Alternative length attribute
    std::string objecttype;      // Object type attribute
    std::string validstructs;    // Valid structs attribute
    std::string validstructextensions; // Valid struct extensions attribute
};

// Type definition (struct, union, enum, bitmask, basetype, handle, funcpointer, include, define)
struct type_definition {
    std::string name;     // Type name (e.g., "VkInstance", "VkStructureType")
    std::string category; // Type category: "struct", "union", "enum", "bitmask", "basetype",
                          // "handle", "funcpointer", "include", "define"
    std::string
        requires;                   // Requires attribute (dependencies)
    std::string parent;             // Parent attribute (for handles)
    std::string objtypeenum;        // Object type enum attribute (for handles)
    std::string returnedonly;       // Returned only attribute (for structs)
    bool requiredlimittype = false; // Required limit type attribute (for structs)
    std::string alias;              // Alias attribute (for type aliases)
    std::vector<std::string> api;   // API filter (e.g., {"vulkan"}, {"vulkansc"})
    std::string comment;            // Optional comment

    // For structs and unions: members
    std::vector<struct_member> members;

    // For enums and bitmasks: bitwidth
    std::string bitwidth;

    // For funcpointer: return type and parameters (stored as text for now)
    std::string funcpointer_text;
};

// Enum value definition
struct enum_value {
    std::string name;             // Enum value name (e.g., "VK_IMAGE_LAYOUT_UNDEFINED")
    std::string value;            // Enum value (e.g., "0", "1", "VK_IMAGE_LAYOUT_GENERAL")
    std::string type;             // Type attribute (e.g., "uint32_t", "float")
    std::string bitpos;           // Bit position (for bitmask enums)
    std::string dir;              // Direction attribute (for bitmask enums: "+", "-")
    std::string alias;            // Alias attribute (for enum aliases)
    std::string extends;          // Extends attribute (for extended enums)
    std::string extnumber;        // Extension number (for extended enums)
    std::string offset;           // Offset attribute (for extended enums)
    std::string comment;          // Optional comment
    std::vector<std::string> api; // API filter
};

// Enum definition
struct enum_definition {
    std::string name;               // Enum name (e.g., "VkImageLayout", "API Constants")
    std::string type;               // Enum type: "enum", "bitmask", "constants"
    std::string bitwidth;           // Bit width attribute
    std::string comment;            // Optional comment
    std::vector<enum_value> values; // Enum values
};

struct parse_options {
    std::vector<std::string> extensions;
    std::vector<std::string> platforms;
    int max_extension_number;
    std::string max_version;                      // Maximum Vulkan version (e.g., "1.2", "1.3")
    std::vector<std::string> extension_blacklist; // Extensions to exclude
    std::vector<std::string> command_blacklist;   // Commands/functions to exclude
};

class registry {
public:
    static parse_options load_options_from_json(const std::filesystem::path& json_path);
    static parse_options
    load_options_from_embedded_json(); // Load from embedded generator_settings.json
    static std::optional<registry> from_xml(std::filesystem::path xml_path,
                                            parse_options options = parse_options());

    const std::unordered_map<std::string, command>& get_commands() const {
        return m_commands;
    }
    const std::unordered_map<std::string, feature>& get_features() const {
        return m_features;
    }
    const std::unordered_map<std::string, extension>& get_extensions() const {
        return m_extensions;
    }
    const std::unordered_map<std::string, platform>& get_platforms() const {
        return m_platforms;
    }
    const std::unordered_map<std::string, type_definition>& get_types() const {
        return m_types;
    }
    const std::unordered_map<std::string, enum_definition>& get_enums() const {
        return m_enums;
    }

private:
    parse_options m_options;
    std::unordered_map<std::string, command> m_commands;
    std::unordered_map<std::string, feature> m_features;
    std::unordered_map<std::string, extension> m_extensions;
    std::unordered_map<std::string, platform> m_platforms;
    std::unordered_map<std::string, type_definition> m_types;
    std::unordered_map<std::string, enum_definition> m_enums;
    std::unordered_set<std::string> m_allowed_commands;

    registry() = default;

    void parse_features(const pugi::xml_node& registry_node);
    void parse_extensions(const pugi::xml_node& registry_node);
    void parse_platforms(const pugi::xml_node& registry_node);
    void parse_commands(const pugi::xml_node& registry_node);
    void parse_types(const pugi::xml_node& registry_node);
    void parse_enums(const pugi::xml_node& registry_node);

    command parse_command(const pugi::xml_node& command_node);
    feature parse_feature(const pugi::xml_node& feature_node);
    extension parse_extension(const pugi::xml_node& extension_node);
    type_definition parse_type(const pugi::xml_node& type_node);
    enum_definition parse_enum_definition(const pugi::xml_node& enums_node);
    struct_member parse_struct_member(const pugi::xml_node& member_node);
    enum_value parse_enum_value(const pugi::xml_node& enum_node);

    bool should_include_extension(const extension& ext) const;
    bool should_include_feature(const feature& feat) const;
    bool should_include_command(const command& cmd) const;
    void collect_allowed_commands();
    static bool version_less_or_equal(const std::string& version1, const std::string& version2);
};

} // namespace vulkan_registry