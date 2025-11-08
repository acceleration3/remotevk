#include "vulkan_registry.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <nlohmann/json.hpp>
#include <pugixml.hpp>
#include <spdlog/spdlog.h>

// Include the embedded generator settings (generated at build time)
#include "generator_settings_embedded.h"

namespace vulkan_registry {

namespace {
// Helper function to extract full type string from a node (proto or param)
// This collects all text including qualifiers, pointers, etc., excluding the name node
// extract_pointers_from_name: if true, extract pointer/reference symbols from name node (for
// params)
std::string extract_type_string(const pugi::xml_node& node,
                                bool extract_pointers_from_name = false) {
    std::ostringstream type_stream;
    pugi::xml_node name_node;

    // First pass: collect all type-related content and find the name node
    for (pugi::xml_node child = node.first_child(); child; child = child.next_sibling()) {
        if (std::string(child.name()) == "name") {
            name_node = child;
            continue;
        }

        // For type nodes and other elements, get their text
        if (child.type() == pugi::node_element) {
            type_stream << child.text().as_string();
        } else if (child.type() == pugi::node_pcdata) {
            // Text nodes between elements (e.g., spaces, asterisks)
            type_stream << child.value();
        }
    }

    // If name node exists and we should extract pointers from it (for parameters)
    if (extract_pointers_from_name && name_node) {
        std::string name_text = name_node.text().as_string();
        if (!name_text.empty()) {
            // Check if name starts with pointer/reference symbols
            size_t pos = 0;
            while (pos < name_text.length() &&
                   (name_text[pos] == '*' || name_text[pos] == '&' || name_text[pos] == ' ')) {
                if (name_text[pos] != ' ') {
                    type_stream << name_text[pos];
                }
                pos++;
            }
        }
    }

    std::string result = type_stream.str();

    // Trim whitespace
    if (!result.empty()) {
        size_t start = result.find_first_not_of(" \t\n\r");
        size_t end = result.find_last_not_of(" \t\n\r");
        if (start != std::string::npos && end != std::string::npos) {
            result = result.substr(start, end - start + 1);
        } else {
            result.clear();
        }
    }

    return result;
}

// Helper functions for parameter classification
bool is_type_const(const std::string& type) {
    return type.find("const") != std::string::npos;
}

bool is_type_pointer(const std::string& type) {
    return type.find('*') != std::string::npos;
}

int get_type_pointer_count(const std::string& type) {
    return std::count(type.begin(), type.end(), '*');
}
} // namespace

parse_options registry::load_options_from_json(const std::filesystem::path& json_path) {
    parse_options options;

    std::ifstream json_file(json_path);
    if (!json_file.is_open()) {
        spdlog::warn("Failed to open JSON settings file: {}, using defaults", json_path.string());
        return options;
    }

    try {
        nlohmann::json j;
        json_file >> j;

        if (j.contains("extensions") && j["extensions"].is_array()) {
            options.extensions.clear();
            for (const auto& ext : j["extensions"]) {
                if (ext.is_string()) {
                    options.extensions.push_back(ext.get<std::string>());
                }
            }
        }

        if (j.contains("platforms") && j["platforms"].is_array()) {
            options.platforms.clear();
            for (const auto& platform : j["platforms"]) {
                if (platform.is_string()) {
                    options.platforms.push_back(platform.get<std::string>());
                }
            }
        }

        if (j.contains("max_version") && j["max_version"].is_string()) {
            options.max_version = j["max_version"].get<std::string>();
        }

        if (j.contains("max_extension_number") && j["max_extension_number"].is_number()) {
            options.max_extension_number = j["max_extension_number"].get<int>();
        }

        if (j.contains("command_blacklist") && j["command_blacklist"].is_array()) {
            options.command_blacklist.clear();
            for (const auto& cmd : j["command_blacklist"]) {
                if (cmd.is_string()) {
                    options.command_blacklist.push_back(cmd.get<std::string>());
                }
            }
        }

        spdlog::info("Loaded settings from JSON: {}", json_path.string());
    } catch (const std::exception& e) {
        spdlog::error("Failed to parse JSON settings file: {}, error: {}", json_path.string(),
                      e.what());
    }

    return options;
}

parse_options registry::load_options_from_embedded_json() {
    parse_options options;

    try {
        nlohmann::json j =
            nlohmann::json::parse(vulkan_registry_internal::embedded_generator_settings_json);

        if (j.contains("extensions") && j["extensions"].is_array()) {
            options.extensions.clear();
            for (const auto& ext : j["extensions"]) {
                if (ext.is_string()) {
                    options.extensions.push_back(ext.get<std::string>());
                }
            }
        }

        if (j.contains("platforms") && j["platforms"].is_array()) {
            options.platforms.clear();
            for (const auto& platform : j["platforms"]) {
                if (platform.is_string()) {
                    options.platforms.push_back(platform.get<std::string>());
                }
            }
        }

        if (j.contains("max_version") && j["max_version"].is_string()) {
            options.max_version = j["max_version"].get<std::string>();
        }

        if (j.contains("max_extension_number") && j["max_extension_number"].is_number()) {
            options.max_extension_number = j["max_extension_number"].get<int>();
        }

        if (j.contains("command_blacklist") && j["command_blacklist"].is_array()) {
            options.command_blacklist.clear();
            for (const auto& cmd : j["command_blacklist"]) {
                if (cmd.is_string()) {
                    options.command_blacklist.push_back(cmd.get<std::string>());
                }
            }
        }

        spdlog::info("Loaded settings from embedded generator_settings.json");
    } catch (const std::exception& e) {
        spdlog::error("Failed to parse embedded JSON settings, error: {}", e.what());
    }

    return options;
}

std::optional<registry> registry::from_xml(std::filesystem::path xml_path, parse_options options) {
    pugi::xml_document xml_document;
    auto result =
        xml_document.load_file(xml_path.c_str(), pugi::parse_default | pugi::parse_declaration);

    if (!result) {
        spdlog::error("Failed to load XML file: {}", xml_path.string());
        return std::nullopt;
    }

    registry reg;
    reg.m_options = options;
    pugi::xml_node registry_node = xml_document.child("registry");

    if (registry_node) {
        // Parse platforms first (needed for extension/platform filtering)
        reg.parse_platforms(registry_node);

        // Parse types and enums (needed before parsing other elements that reference them)
        reg.parse_types(registry_node);
        reg.parse_enums(registry_node);

        // Parse extensions first to build the allowed commands set
        // If only max_version is set (no extension/platform filters), we still need to parse all
        // extensions to collect their commands
        reg.parse_extensions(registry_node);

        // Parse features (will be filtered by max_version)
        reg.parse_features(registry_node);

        // Collect allowed commands from filtered extensions and features
        reg.collect_allowed_commands();

        // Parse commands (will be filtered based on allowed set)
        reg.parse_commands(registry_node);
    }

    return reg;
}

void registry::parse_commands(const pugi::xml_node& registry_node) {
    pugi::xml_node commands_node = registry_node.child("commands");
    if (!commands_node) {
        return;
    }

    // If no filtering is needed, include all commands
    bool filter_commands = !m_options.extensions.empty() || !m_options.platforms.empty() ||
                           !m_options.max_version.empty() || !m_options.extension_blacklist.empty();

    for (pugi::xml_node command_node = commands_node.child("command"); command_node;
         command_node = command_node.next_sibling("command")) {
        command cmd = parse_command(command_node);
        if (!cmd.name.empty()) {
            // Check if command should be included (not blacklisted and matches filters)
            if (should_include_command(cmd)) {
                // Only include command if filtering is disabled or command is in allowed set
                if (!filter_commands ||
                    m_allowed_commands.find(cmd.name) != m_allowed_commands.end()) {
                    m_commands[cmd.name] = std::move(cmd);
                }
            }
        }
    }
}

void registry::parse_platforms(const pugi::xml_node& registry_node) {
    pugi::xml_node platforms_node = registry_node.child("platforms");
    if (!platforms_node) {
        return;
    }

    for (pugi::xml_node platform_node = platforms_node.child("platform"); platform_node;
         platform_node = platform_node.next_sibling("platform")) {
        platform plat;
        plat.name = platform_node.attribute("name").as_string();
        plat.protect = platform_node.attribute("protect").as_string();
        plat.comment = platform_node.attribute("comment").as_string();

        if (!plat.name.empty()) {
            m_platforms[plat.name] = std::move(plat);
        }
    }
}

void registry::parse_features(const pugi::xml_node& registry_node) {
    for (pugi::xml_node feature_node = registry_node.child("feature"); feature_node;
         feature_node = feature_node.next_sibling("feature")) {
        feature feat = parse_feature(feature_node);
        if (!feat.name.empty()) {
            // Filter features based on max_version
            if (should_include_feature(feat)) {
                m_features[feat.name] = std::move(feat);
            }
        }
    }
}

void registry::parse_extensions(const pugi::xml_node& registry_node) {
    pugi::xml_node extensions_node = registry_node.child("extensions");
    if (!extensions_node) {
        return;
    }

    for (pugi::xml_node extension_node = extensions_node.child("extension"); extension_node;
         extension_node = extension_node.next_sibling("extension")) {
        extension ext = parse_extension(extension_node);
        if (!ext.name.empty()) {
            // Filter extensions based on options
            if (should_include_extension(ext)) {
                m_extensions[ext.name] = std::move(ext);
            }
        }
    }
}

command registry::parse_command(const pugi::xml_node& command_node) {
    command cmd;

    // Parse proto (return type and name)
    pugi::xml_node proto_node = command_node.child("proto");
    if (proto_node) {
        pugi::xml_node name_node = proto_node.child("name");

        // Extract full return type including qualifiers and pointers
        // Don't extract pointers from name for return types
        cmd.return_type = extract_type_string(proto_node, false);

        if (name_node) {
            cmd.name = name_node.text().as_string();
        }
    }

    // Parse export attribute
    std::string export_str = command_node.attribute("export").as_string();
    if (!export_str.empty()) {
        size_t pos = 0;
        while ((pos = export_str.find(',')) != std::string::npos) {
            cmd.export_apis.push_back(export_str.substr(0, pos));
            export_str.erase(0, pos + 1);
        }
        if (!export_str.empty()) {
            cmd.export_apis.push_back(export_str);
        }
    }

    // Parse api attribute
    std::string api_str = command_node.attribute("api").as_string();
    if (!api_str.empty()) {
        size_t pos = 0;
        while ((pos = api_str.find(',')) != std::string::npos) {
            cmd.api.push_back(api_str.substr(0, pos));
            api_str.erase(0, pos + 1);
        }
        if (!api_str.empty()) {
            cmd.api.push_back(api_str);
        }
    }

    // Parse allownoqueues attribute
    cmd.allownoqueues = command_node.attribute("allownoqueues").as_bool(false);

    // Parse successcodes
    std::string codes = command_node.attribute("successcodes").as_string();
    if (!codes.empty()) {
        size_t pos = 0;
        while ((pos = codes.find(',')) != std::string::npos) {
            cmd.success_codes.push_back(codes.substr(0, pos));
            codes.erase(0, pos + 1);
        }
        if (!codes.empty()) {
            cmd.success_codes.push_back(codes);
        }
    }

    // Parse errorcodes
    std::string error_codes_str = command_node.attribute("errorcodes").as_string();
    if (!error_codes_str.empty()) {
        size_t pos = 0;
        while ((pos = error_codes_str.find(',')) != std::string::npos) {
            cmd.error_codes.push_back(error_codes_str.substr(0, pos));
            error_codes_str.erase(0, pos + 1);
        }
        if (!error_codes_str.empty()) {
            cmd.error_codes.push_back(error_codes_str);
        }
    }

    // Parse parameters
    for (pugi::xml_node param_node = command_node.child("param"); param_node;
         param_node = param_node.next_sibling("param")) {
        // Filter parameters by API - only include "vulkan" or parameters without api attribute
        // Skip parameters that are exclusively for "vulkansc"
        std::string param_api = param_node.attribute("api").as_string();
        if (param_api == "vulkansc") {
            continue; // Skip parameters exclusively for Vulkan SC
        }

        command_parameter param;

        pugi::xml_node name_node = param_node.child("name");

        // Extract full parameter type including qualifiers and pointers
        // Extract pointers from name if present (e.g., "*pCreateInfo" -> type gets the "*")
        param.type = extract_type_string(param_node, true);

        if (name_node) {
            std::string name_text = name_node.text().as_string();
            // Remove leading pointer/reference symbols and spaces from name
            // (they've been added to the type)
            size_t pos = 0;
            while (pos < name_text.length() &&
                   (name_text[pos] == '*' || name_text[pos] == '&' || name_text[pos] == ' ')) {
                pos++;
            }
            param.name = name_text.substr(pos);
        }

        param.optional = param_node.attribute("optional").as_bool(false);
        param.externsync = param_node.attribute("externsync").as_bool(false);
        param.len = param_node.attribute("len").as_string();
        param.noautovalidity = param_node.attribute("noautovalidity").as_bool(false);
        param.selector = param_node.attribute("selector").as_string();
        param.selectoroffset = param_node.attribute("selectoroffset").as_string();
        param.stride = param_node.attribute("stride").as_string();
        cmd.params.push_back(param);
    }

    // Parse implicit extern sync params
    pugi::xml_node implicit_sync_node = command_node.child("implicitexternsyncparams");
    if (implicit_sync_node) {
        for (pugi::xml_node param_node = implicit_sync_node.child("param"); param_node;
             param_node = param_node.next_sibling("param")) {
            cmd.implicit_extern_sync.push_back(param_node.text().as_string());
        }
    }

    return cmd;
}

feature registry::parse_feature(const pugi::xml_node& feature_node) {
    feature feat;

    feat.name = feature_node.attribute("name").as_string();
    feat.number = feature_node.attribute("number").as_string();
    feat.depends = feature_node.attribute("depends").as_string();
    feat.comment = feature_node.attribute("comment").as_string();

    // Parse api attribute
    std::string api_str = feature_node.attribute("api").as_string();
    if (!api_str.empty()) {
        size_t pos = 0;
        while ((pos = api_str.find(',')) != std::string::npos) {
            feat.apis.push_back(api_str.substr(0, pos));
            api_str.erase(0, pos + 1);
        }
        if (!api_str.empty()) {
            feat.apis.push_back(api_str);
        }
    }

    // Parse require blocks
    for (pugi::xml_node require_node = feature_node.child("require"); require_node;
         require_node = require_node.next_sibling("require")) {
        // Parse types
        for (pugi::xml_node type_node = require_node.child("type"); type_node;
             type_node = type_node.next_sibling("type")) {
            std::string type_name = type_node.attribute("name").as_string();
            if (!type_name.empty()) {
                feat.required_types.push_back(type_name);
            }
        }

        // Parse enums - parse full enum value information
        for (pugi::xml_node enum_node = require_node.child("enum"); enum_node;
             enum_node = enum_node.next_sibling("enum")) {
            std::string enum_name = enum_node.attribute("name").as_string();
            if (!enum_name.empty()) {
                feat.required_enums.push_back(enum_name);
            }

            // If this enum value extends an existing enum, add it to that enum definition
            std::string extends = enum_node.attribute("extends").as_string();
            if (!extends.empty()) {
                enum_value enum_val = parse_enum_value(enum_node);
                // Find the enum definition and add this value to it
                auto enum_it = m_enums.find(extends);
                if (enum_it != m_enums.end()) {
                    enum_it->second.values.push_back(std::move(enum_val));
                } else {
                    // Enum definition doesn't exist yet, create it
                    enum_definition enum_def;
                    enum_def.name = extends;
                    enum_def.type = "enum"; // Default type
                    enum_def.values.push_back(std::move(enum_val));
                    m_enums[extends] = std::move(enum_def);
                }
            }
        }

        // Parse commands
        for (pugi::xml_node command_node = require_node.child("command"); command_node;
             command_node = command_node.next_sibling("command")) {
            std::string cmd_name = command_node.attribute("name").as_string();
            if (!cmd_name.empty()) {
                feat.required_commands.push_back(cmd_name);
            }
        }

        // Parse nested features
        for (pugi::xml_node feature_req_node = require_node.child("feature"); feature_req_node;
             feature_req_node = feature_req_node.next_sibling("feature")) {
            feature_requirement feat_req;
            feat_req.name = feature_req_node.attribute("name").as_string();
            feat_req.struct_name = feature_req_node.attribute("struct").as_string();
            feat_req.depends = feature_req_node.attribute("depends").as_string();
            feat.required_features.push_back(std::move(feat_req));
        }
    }

    return feat;
}

extension registry::parse_extension(const pugi::xml_node& extension_node) {
    extension ext;

    ext.name = extension_node.attribute("name").as_string();
    ext.number = extension_node.attribute("number").as_int(0);
    ext.type = extension_node.attribute("type").as_string();
    ext.author = extension_node.attribute("author").as_string();
    ext.contact = extension_node.attribute("contact").as_string();
    ext.depends = extension_node.attribute("depends").as_string();
    ext.nofeatures = extension_node.attribute("nofeatures").as_bool(false);
    ext.platform = extension_node.attribute("platform").as_string();
    ext.deprecatedby = extension_node.attribute("deprecatedby").as_string();
    ext.promotedto = extension_node.attribute("promotedto").as_string();
    ext.specialuse = extension_node.attribute("specialuse").as_string();

    // Parse supported attribute
    std::string supported_str = extension_node.attribute("supported").as_string();
    if (!supported_str.empty()) {
        size_t pos = 0;
        while ((pos = supported_str.find(',')) != std::string::npos) {
            ext.supported_apis.push_back(supported_str.substr(0, pos));
            supported_str.erase(0, pos + 1);
        }
        if (!supported_str.empty()) {
            ext.supported_apis.push_back(supported_str);
        }
    }

    // Parse ratified attribute
    std::string ratified_str = extension_node.attribute("ratified").as_string();
    if (!ratified_str.empty()) {
        size_t pos = 0;
        while ((pos = ratified_str.find(',')) != std::string::npos) {
            ext.ratified_apis.push_back(ratified_str.substr(0, pos));
            ratified_str.erase(0, pos + 1);
        }
        if (!ratified_str.empty()) {
            ext.ratified_apis.push_back(ratified_str);
        }
    }

    // Parse require blocks
    for (pugi::xml_node require_node = extension_node.child("require"); require_node;
         require_node = require_node.next_sibling("require")) {
        extension_requirement req;
        req.depends = require_node.attribute("depends").as_string();
        req.comment = require_node.attribute("comment").as_string();
        req.profile = require_node.attribute("profile").as_string();
        req.extension = require_node.attribute("extension").as_string();
        req.feature = require_node.attribute("feature").as_string();

        // Parse api attribute
        std::string api_str = require_node.attribute("api").as_string();
        if (!api_str.empty()) {
            size_t pos = 0;
            while ((pos = api_str.find(',')) != std::string::npos) {
                req.api.push_back(api_str.substr(0, pos));
                api_str.erase(0, pos + 1);
            }
            if (!api_str.empty()) {
                req.api.push_back(api_str);
            }
        }

        // Parse types
        for (pugi::xml_node type_node = require_node.child("type"); type_node;
             type_node = type_node.next_sibling("type")) {
            std::string type_name = type_node.attribute("name").as_string();
            if (!type_name.empty()) {
                req.types.push_back(type_name);
            }
        }

        // Parse enums - parse full enum value information
        for (pugi::xml_node enum_node = require_node.child("enum"); enum_node;
             enum_node = enum_node.next_sibling("enum")) {
            std::string enum_name = enum_node.attribute("name").as_string();
            if (!enum_name.empty()) {
                req.enums.push_back(enum_name);
            }

            // If this enum value extends an existing enum, add it to that enum definition
            std::string extends = enum_node.attribute("extends").as_string();
            if (!extends.empty()) {
                enum_value enum_val = parse_enum_value(enum_node);
                // Find the enum definition and add this value to it
                auto enum_it = m_enums.find(extends);
                if (enum_it != m_enums.end()) {
                    enum_it->second.values.push_back(std::move(enum_val));
                } else {
                    // Enum definition doesn't exist yet, create it
                    enum_definition enum_def;
                    enum_def.name = extends;
                    enum_def.type = "enum"; // Default type
                    enum_def.values.push_back(std::move(enum_val));
                    m_enums[extends] = std::move(enum_def);
                }
            }
        }

        // Parse commands
        for (pugi::xml_node command_node = require_node.child("command"); command_node;
             command_node = command_node.next_sibling("command")) {
            std::string cmd_name = command_node.attribute("name").as_string();
            if (!cmd_name.empty()) {
                req.commands.push_back(cmd_name);
            }
        }

        ext.requirements.push_back(std::move(req));
    }

    return ext;
}

bool registry::should_include_extension(const extension& ext) const {
    // Check blacklist first - blacklisted extensions are always excluded
    for (const auto& blacklisted : m_options.extension_blacklist) {
        if (ext.name == blacklisted) {
            return false;
        }
    }

    // If no extension/platform filtering is specified, include all extensions (except blacklisted)
    // This allows max_version-only filtering to still include all extensions
    if (m_options.extensions.empty() && m_options.platforms.empty()) {
        // Still check max_extension_number if specified
        if (m_options.max_extension_number > 0 && ext.number > m_options.max_extension_number) {
            return false;
        }
        return true;
    }

    // Check extension name filter
    bool matches_extension = m_options.extensions.empty();
    if (!matches_extension) {
        for (const auto& ext_name : m_options.extensions) {
            if (ext.name == ext_name) {
                matches_extension = true;
                break;
            }
        }
    }

    // Check platform filter
    bool matches_platform = m_options.platforms.empty();
    if (!matches_platform) {
        // If extension has no platform, it's cross-platform and should be included
        if (ext.platform.empty()) {
            matches_platform = true;
        } else {
            // Extension has a platform - check if it matches any of the specified platforms
            matches_platform = false;
            for (const auto& platform_name : m_options.platforms) {
                if (ext.platform == platform_name) {
                    matches_platform = true;
                    break;
                }
            }
        }
    }

    // Check max_extension_number
    if (m_options.max_extension_number > 0 && ext.number > m_options.max_extension_number) {
        return false;
    }

    // Extension must match both filters (if specified)
    return matches_extension && matches_platform;
}

void registry::collect_allowed_commands() {
    // If no filtering is needed, don't populate allowed_commands (empty set means include all)
    if (m_options.extensions.empty() && m_options.platforms.empty() &&
        m_options.max_version.empty() && m_options.extension_blacklist.empty()) {
        return;
    }

    // Collect all commands from filtered extensions
    for (const auto& [ext_name, ext] : m_extensions) {
        for (const auto& req : ext.requirements) {
            for (const auto& cmd_name : req.commands) {
                m_allowed_commands.insert(cmd_name);
            }
        }
    }

    // Also collect commands from filtered features
    for (const auto& [feat_name, feat] : m_features) {
        for (const auto& cmd_name : feat.required_commands) {
            m_allowed_commands.insert(cmd_name);
        }
    }
}

bool registry::should_include_feature(const feature& feat) const {
    // Exclude Vulkan SC features - only include regular Vulkan features
    // Check if feature only supports vulkansc API (not vulkan)
    bool has_vulkan_api = false;
    for (const auto& api : feat.apis) {
        if (api == "vulkan") {
            has_vulkan_api = true;
            break;
        }
    }
    // If feature doesn't support "vulkan" API, exclude it (e.g., Vulkan SC-only features)
    if (!has_vulkan_api && !feat.apis.empty()) {
        return false;
    }

    // If no max_version is specified, include all features
    if (m_options.max_version.empty()) {
        return true;
    }

    // Compare feature version with max_version
    return version_less_or_equal(feat.number, m_options.max_version);
}

bool registry::should_include_command(const command& cmd) const {
    // Check blacklist first - blacklisted commands are always excluded
    for (const auto& blacklisted : m_options.command_blacklist) {
        if (cmd.name == blacklisted) {
            return false;
        }
    }

    // If not blacklisted, include the command
    return true;
}

bool registry::version_less_or_equal(const std::string& version1, const std::string& version2) {
    // Parse version strings like "1.0", "1.1", "1.2", etc.
    // Format is "major.minor"

    if (version1.empty() || version2.empty()) {
        return false;
    }

    size_t dot1 = version1.find('.');
    size_t dot2 = version2.find('.');

    if (dot1 == std::string::npos || dot2 == std::string::npos) {
        return false;
    }

    int major1 = std::stoi(version1.substr(0, dot1));
    int minor1 = std::stoi(version1.substr(dot1 + 1));
    int major2 = std::stoi(version2.substr(0, dot2));
    int minor2 = std::stoi(version2.substr(dot2 + 1));

    if (major1 < major2) {
        return true;
    }
    if (major1 > major2) {
        return false;
    }
    // major1 == major2
    return minor1 <= minor2;
}

void registry::parse_types(const pugi::xml_node& registry_node) {
    pugi::xml_node types_node = registry_node.child("types");
    if (!types_node) {
        return;
    }

    for (pugi::xml_node type_node = types_node.child("type"); type_node;
         type_node = type_node.next_sibling("type")) {
        type_definition type_def = parse_type(type_node);
        // Store type if it has a name or is a meaningful category (include, define, etc.)
        if (!type_def.name.empty()) {
            m_types[type_def.name] = std::move(type_def);
        } else if (!type_def.category.empty() &&
                   (type_def.category == "include" || type_def.category == "define")) {
            // For includes/defines without explicit names, use a composite key
            // based on category and text content hash or position
            // For now, we'll use the text content as part of the key if available
            std::string key = type_def.category + ":" + type_def.funcpointer_text;
            if (!key.empty() && key != type_def.category + ":") {
                m_types[key] = std::move(type_def);
            }
        }
    }
}

type_definition registry::parse_type(const pugi::xml_node& type_node) {
    type_definition type_def;

    type_def.name = type_node.attribute("name").as_string();
    type_def.category = type_node.attribute("category").as_string();
    type_def.
        requires
    = type_node.attribute("requires").as_string();
    type_def.parent = type_node.attribute("parent").as_string();
    type_def.objtypeenum = type_node.attribute("objtypeenum").as_string();
    type_def.returnedonly = type_node.attribute("returnedonly").as_string();
    type_def.requiredlimittype = type_node.attribute("requiredlimittype").as_bool(false);
    type_def.alias = type_node.attribute("alias").as_string();
    type_def.comment = type_node.attribute("comment").as_string();
    type_def.bitwidth = type_node.attribute("bitwidth").as_string();

    // Parse api attribute
    std::string api_str = type_node.attribute("api").as_string();
    if (!api_str.empty()) {
        size_t pos = 0;
        while ((pos = api_str.find(',')) != std::string::npos) {
            type_def.api.push_back(api_str.substr(0, pos));
            api_str.erase(0, pos + 1);
        }
        if (!api_str.empty()) {
            type_def.api.push_back(api_str);
        }
    }

    // For structs and unions, parse members
    if (type_def.category == "struct" || type_def.category == "union") {
        for (pugi::xml_node member_node = type_node.child("member"); member_node;
             member_node = member_node.next_sibling("member")) {
            type_def.members.push_back(parse_struct_member(member_node));
        }
    }

    // For funcpointer, store the text content
    if (type_def.category == "funcpointer") {
        // Collect all text content from the type node
        std::ostringstream funcpointer_stream;
        for (pugi::xml_node child = type_node.first_child(); child; child = child.next_sibling()) {
            if (child.type() == pugi::node_pcdata) {
                funcpointer_stream << child.value();
            } else if (child.type() == pugi::node_element) {
                funcpointer_stream << child.text().as_string();
            }
        }
        type_def.funcpointer_text = funcpointer_stream.str();
    }

    // For include and define, store the text content
    if (type_def.category == "include" || type_def.category == "define") {
        std::ostringstream text_stream;
        for (pugi::xml_node child = type_node.first_child(); child; child = child.next_sibling()) {
            if (child.type() == pugi::node_pcdata) {
                text_stream << child.value();
            } else if (child.type() == pugi::node_element) {
                text_stream << child.text().as_string();
            }
        }
        type_def.funcpointer_text = text_stream.str(); // Reuse this field for text content
    }

    return type_def;
}

struct_member registry::parse_struct_member(const pugi::xml_node& member_node) {
    struct_member member;

    // Extract type and name from member node
    // Similar to extract_type_string but for members
    member.type = extract_type_string(member_node, true);

    pugi::xml_node name_node = member_node.child("name");
    if (name_node) {
        std::string name_text = name_node.text().as_string();
        // Remove leading pointer/reference symbols and spaces from name
        size_t pos = 0;
        while (pos < name_text.length() &&
               (name_text[pos] == '*' || name_text[pos] == '&' || name_text[pos] == ' ')) {
            pos++;
        }
        member.name = name_text.substr(pos);
    }

    // Parse all member attributes
    member.optional = member_node.attribute("optional").as_bool(false);
    member.externsync = member_node.attribute("externsync").as_bool(false);
    member.len = member_node.attribute("len").as_string();
    member.noautovalidity = member_node.attribute("noautovalidity").as_bool(false);
    member.values = member_node.attribute("values").as_string();
    member.limittype = member_node.attribute("limittype").as_string();
    member.selector = member_node.attribute("selector").as_string();
    member.selectoroffset = member_node.attribute("selectoroffset").as_string();
    member.stride = member_node.attribute("stride").as_string();
    member.comment = member_node.attribute("comment").as_string();
    member.altlen = member_node.attribute("altlen").as_string();
    member.objecttype = member_node.attribute("objecttype").as_string();
    member.validstructs = member_node.attribute("validstructs").as_string();
    member.validstructextensions = member_node.attribute("validstructextensions").as_string();

    return member;
}

void registry::parse_enums(const pugi::xml_node& registry_node) {
    for (pugi::xml_node enums_node = registry_node.child("enums"); enums_node;
         enums_node = enums_node.next_sibling("enums")) {
        enum_definition enum_def = parse_enum_definition(enums_node);
        if (!enum_def.name.empty()) {
            m_enums[enum_def.name] = std::move(enum_def);
        }
    }
}

enum_definition registry::parse_enum_definition(const pugi::xml_node& enums_node) {
    enum_definition enum_def;

    enum_def.name = enums_node.attribute("name").as_string();
    enum_def.type = enums_node.attribute("type").as_string();
    enum_def.bitwidth = enums_node.attribute("bitwidth").as_string();
    enum_def.comment = enums_node.attribute("comment").as_string();

    // Parse enum values
    for (pugi::xml_node enum_node = enums_node.child("enum"); enum_node;
         enum_node = enum_node.next_sibling("enum")) {
        enum_def.values.push_back(parse_enum_value(enum_node));
    }

    return enum_def;
}

enum_value registry::parse_enum_value(const pugi::xml_node& enum_node) {
    enum_value value;

    value.name = enum_node.attribute("name").as_string();
    value.value = enum_node.attribute("value").as_string();
    value.type = enum_node.attribute("type").as_string();
    value.bitpos = enum_node.attribute("bitpos").as_string();
    value.dir = enum_node.attribute("dir").as_string();
    value.alias = enum_node.attribute("alias").as_string();
    value.extends = enum_node.attribute("extends").as_string();
    value.extnumber = enum_node.attribute("extnumber").as_string();
    value.offset = enum_node.attribute("offset").as_string();
    value.comment = enum_node.attribute("comment").as_string();

    // Parse api attribute
    std::string api_str = enum_node.attribute("api").as_string();
    if (!api_str.empty()) {
        size_t pos = 0;
        while ((pos = api_str.find(',')) != std::string::npos) {
            value.api.push_back(api_str.substr(0, pos));
            api_str.erase(0, pos + 1);
        }
        if (!api_str.empty()) {
            value.api.push_back(api_str);
        }
    }

    return value;
}

} // namespace vulkan_registry