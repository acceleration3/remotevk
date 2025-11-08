#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

#include <cstring>
#include <vector>

#include <spdlog/spdlog.h>

#include "vulkan_registry.h"

namespace vk = vulkan_registry;

struct struct_member {
    std::string type;
    std::string name;
    std::string comment;
};

class command_parser {
public:
    command_parser(const vk::command& command) : m_command(command) {}

    void parse() {
        // Get the len attributes from all parameters
        parse_len_parameters();

        // Parse the parameters
        parse_parameters();

        // Generate constructor parameters string
        generate_constructor_parameters();
    }

    const std::vector<struct_member>& get_request_members() const {
        return m_request_members;
    }

    const std::vector<struct_member>& get_response_members() const {
        return m_response_members;
    }

    const std::vector<vk::command_parameter>& get_original_request_parameters() const {
        return m_original_request_params;
    }

    // Get cached constructor parameter string
    const std::string& get_constructor_parameters() const {
        return m_constructor_parameters;
    }

private:
    const vk::command& m_command;
    std::vector<std::string> m_len_parameters;
    std::vector<struct_member> m_request_members;
    std::vector<struct_member> m_response_members;
    std::vector<vk::command_parameter> m_original_request_params;
    std::string m_constructor_parameters;

    bool is_pointer_type(const std::string& type) {
        return type.find('*') != std::string::npos;
    }

    int get_pointer_count(const std::string& type) {
        return std::count(type.begin(), type.end(), '*');
    }

    bool is_const_type(const std::string& type) {
        return type.find("const") != std::string::npos;
    }

    bool is_fixed_size_array_type(const std::string& type) {
        size_t bracket_pos = type.find_last_of('[');
        if (bracket_pos != std::string::npos) {
            size_t close_bracket = type.find(']', bracket_pos);
            return close_bracket != std::string::npos;
        }
        return false;
    }

    // Generate and cache constructor parameter string from original Vulkan parameters
    void generate_constructor_parameters() {
        m_constructor_parameters.clear();
        for (size_t i = 0; i < m_original_request_params.size(); i++) {
            const auto& param = m_original_request_params[i];
            std::string base_type = param.type;
            std::string array_suffix = "";

            // Handle fixed-size array types using existing helper
            if (is_fixed_size_array_type(param.type)) {
                std::size_t array_length = extract_fixed_size_array_length(param.type);
                array_suffix = "[" + std::to_string(array_length) + "]";
                // Remove array brackets from type using existing helper
                base_type = remove_fixed_size_array_qualifier(base_type);
            }

            m_constructor_parameters += base_type;
            if (!array_suffix.empty()) {
                m_constructor_parameters += " " + param.name + array_suffix;
            } else {
                m_constructor_parameters += " " + param.name;
            }
            if (i < m_original_request_params.size() - 1) {
                m_constructor_parameters += ", ";
            }
        }
    }

    std::size_t extract_fixed_size_array_length(const std::string& type) {
        size_t bracket_pos = type.find_last_of('[');
        if (bracket_pos != std::string::npos) {
            size_t close_bracket = type.find(']', bracket_pos);
            if (close_bracket != std::string::npos) {
                return std::stoull(type.substr(bracket_pos + 1, close_bracket - bracket_pos - 1));
            }
        }
        return 0;
    }

    std::string remove_const_qualifier(const std::string& type) {
        std::string result = type;

        // Handle "const " at the beginning
        if (result.size() >= 6 && result.substr(0, 6) == "const ") {
            result = result.substr(6);
        } else if (result.size() >= 5 && result.substr(0, 5) == "const") {
            result = result.substr(5);
        }

        // Trim leading whitespace after removing const
        while (!result.empty() && std::isspace(result.front())) {
            result.erase(0, 1);
        }

        return result;
    }

    std::string remove_pointer_qualifier(const std::string& type) {
        std::string result = type;
        while (result.back() == '*') {
            result.pop_back();
        }
        return result;
    }

    std::string remove_fixed_size_array_qualifier(const std::string& type) {
        std::string result = type;
        size_t bracket_pos = result.find_last_of('[');
        if (bracket_pos != std::string::npos) {
            result = result.substr(0, bracket_pos);
        }
        return result;
    }

    std::string get_base_type(const std::string& type) {
        std::string base_type = type;
        base_type = remove_const_qualifier(base_type);
        base_type = remove_pointer_qualifier(base_type);
        base_type = remove_fixed_size_array_qualifier(base_type);
        return base_type;
    }

    void parse_len_parameters() {
        for (const auto& param : m_command.params) {
            if (param.len.empty()) {
                continue;
            }
            m_len_parameters.push_back(param.len);
        }
    }

    std::pair<std::string, std::string> get_member_type(const std::string& type,
                                                        std::string len_parameter) {
        std::string base_type = get_base_type(type);
        bool is_const = is_const_type(type);
        bool is_pointer = is_pointer_type(type);

        if (base_type == "void") {
            if (is_pointer) {
                int pointer_count = get_pointer_count(type);
                if (pointer_count == 1) {
                    return {"std::vector<std::uint8_t>", type};
                } else if (pointer_count == 2) {
                    return {"void*", ""};
                }
            }
        }

        if (is_fixed_size_array_type(type)) {
            std::size_t array_length = extract_fixed_size_array_length(type);
            return {"std::array<" + base_type + ", " + std::to_string(array_length) + ">", type};
        }

        if (is_pointer) {
            int pointer_count = get_pointer_count(type);
            if (pointer_count == 1) {
                if (!len_parameter.empty()) {
                    return {"std::vector<" + base_type + ">", "count: " + len_parameter};
                } else if (is_const) {
                    return {"std::optional<" + base_type + ">", type};
                }
            }
        }
        return {type, ""};
    }

    bool is_output_parameter(const vk::command_parameter& param) {
        bool is_pointer = is_pointer_type(param.type);
        bool is_const = is_const_type(param.type);
        return is_pointer && !is_const;
    }

    void parse_request_member(const vk::command_parameter& param) {
        auto [type, comment] = get_member_type(param.type, param.len);
        m_request_members.push_back({type, param.name, comment});
    }

    void parse_response_member(const vk::command_parameter& param) {
        auto [type, comment] = get_member_type(param.type, param.len);
        m_response_members.push_back({type, param.name, comment});
    }

    void parse_parameters() {
        for (const auto& param : m_command.params) {
            // Find if this parameter is in the len parameters and skip if it is
            auto it = std::find(m_len_parameters.begin(), m_len_parameters.end(), param.name);
            if (it != m_len_parameters.end()) {
                continue;
            }

            // Check if this parameter is an input parameter and parse accordingly
            bool is_output = is_output_parameter(param);
            if (is_output) {
                parse_response_member(param);
            } else {
                parse_request_member(param);
                // Store original parameter for constructor
                m_original_request_params.push_back(param);
            }
        }

        // Parse the return type
        if (m_command.return_type != "void") {
            auto [return_type, comment] = get_member_type(m_command.return_type, "");
            m_response_members.push_back({return_type, "result", "return value"});
        }
    }
};

void generate_message_types(const vk::registry& registry, const std::filesystem::path& path) {
    std::ofstream file(path);
    file << "// Generated by remotevk-messages-generator\n";
    file << "// Generated timestamp: " << __TIMESTAMP__ << "\n";
    file << "\n";
    file << "#pragma once\n";
    file << "\n";
    file << "enum class message_types\n";
    file << "{\n";
    for (const auto& command : registry.get_commands()) {
        file << "    " << command.first << "_request,\n";
        file << "    " << command.first << "_response,\n";
    }
    file << "};";
}

void generate_message_declarations(const vk::registry& registry, const vk::parse_options& options,
                                   const std::filesystem::path& path) {

    std::ofstream file(path);
    file << "// Generated by remotevk-messages-generator\n";
    file << "// Generated timestamp: " << __TIMESTAMP__ << "\n";
    file << "\n";
    file << "#pragma once\n";
    file << "\n";
    file << "#include <optional>\n";
    file << "#include <vector>\n";
    file << "#include <array>\n";
    file << "\n";
    file << "#include <vulkan/vulkan.h>\n";
    // Add all platform-specific headers based on platforms in the registry
    for (const auto& [name, platform] : registry.get_platforms()) {
        if (std::find(options.platforms.begin(), options.platforms.end(), name) !=
            options.platforms.end()) {
            file << "#include <vulkan/vulkan_" << name << ".h>\n";
        }
    }
    file << "\n";
    file << "#include \"message_types.h\"\n";
    file << "#include \"byte_stream.h\"\n";
    file << "#include \"byte_view.h\"\n";

    file << "\n";
    for (const auto& command : registry.get_commands()) {
        command_parser parser(command.second);
        parser.parse();

        file << "// " << command.first << "\n";

        // Response struct
        file << "struct " << command.first << "_response {\n";
        for (const auto& member : parser.get_response_members()) {
            file << "    " << member.type << " " << member.name << ";";
            if (!member.comment.empty()) {
                file << " // " << member.comment;
            }
            file << "\n";
        }
        file << "    void serialize(byte_stream& out);\n";
        file << "    void deserialize(byte_view& in);\n";
        file << "};\n";

        // Request struct
        std::string struct_name = command.first + "_request";
        file << "struct " << struct_name << " {\n";
        for (const auto& member : parser.get_request_members()) {
            file << "    " << member.type << " " << member.name << ";";
            if (!member.comment.empty()) {
                file << " // " << member.comment;
            }
            file << "\n";
        }
        // Use original Vulkan function parameters for constructor
        std::string constructor_params = parser.get_constructor_parameters();
        file << "    " << struct_name << "() noexcept = default;\n";
        if (!constructor_params.empty()) {
            file << "    " << struct_name << "(" << constructor_params << ");\n";
        }
        file << "    " << command.first << "_response call(byte_view& in);\n";
        file << "    void serialize(byte_stream& out);\n";
        file << "};\n";

        file << "\n";
    }
}

void generate_message_implementations(const vk::registry& registry,
                                      const std::filesystem::path& path) {
    std::ofstream file(path);
    file << "// Generated by remotevk-messages-generator\n";
    file << "// Generated timestamp: " << __TIMESTAMP__ << "\n";
    file << "\n";
    file << "#include \"messages.h\"\n";
    file << "\n";
    file << "#include <spdlog/spdlog.h>\n";
    file << "\n";
    for (const auto& command : registry.get_commands()) {
        command_parser parser(command.second);
        parser.parse();

        file << "// " << command.first << "\n";
        file << "void " << command.first << "_response::serialize(byte_stream& out) {\n";
        file << "    spdlog::error(\"Not implemented: " << command.first
             << "_response::serialize\");\n";
        file << "}\n";
        file << "void " << command.first << "_response::deserialize(byte_view& in) {\n";
        file << "    spdlog::error(\"Not implemented: " << command.first
             << "_response::deserialize\");\n";
        file << "}\n";
        std::string struct_name = command.first + "_request";
        // Use original Vulkan function parameters for constructor
        std::string constructor_params = parser.get_constructor_parameters();
        if (!constructor_params.empty()) {
            file << struct_name << "::" << struct_name << "(" << constructor_params << ") {\n";
            file << "    // TODO: Initialize members\n";
            file << "}\n";
        }
        file << "void " << command.first << "_request::serialize(byte_stream& out) {\n";
        file << "    spdlog::error(\"Not implemented: " << command.first
             << "_request::serialize\");\n";
        file << "}\n";
        file << command.first << "_response " << command.first
             << "_request::call(byte_view& in) {\n";
        file << "    spdlog::error(\"Not implemented: " << command.first << "_request::call\");\n";
        file << "    return {};\n";
        file << "}\n";
    }
}

int main(int argc, char** argv) {
    if (argc != 5) {
        spdlog::error("Usage: shared_source_generator <vulkan_registry_path> "
                      "<generated_headers_path> <generated_sources_path> <settings_json_path>");
        return 1;
    }
    std::string vulkan_registry_path = argv[1];
    std::filesystem::path generated_headers_path = argv[2];
    std::filesystem::path generated_sources_path = argv[3];
    std::string settings_json_path = argv[4];

    spdlog::info("Starting remotevk-shared-generator: {} {} {}", vulkan_registry_path,
                 generated_headers_path.string(), generated_sources_path.string());

    vk::parse_options options = vk::registry::load_options_from_json(settings_json_path);
    auto registry = vk::registry::from_xml(vulkan_registry_path, options);
    if (!registry) {
        spdlog::error("Failed to load Vulkan registry");
        return 1;
    }

    std::filesystem::path message_types_file_path = generated_headers_path / "message_types.h";
    generate_message_types(*registry, message_types_file_path);

    std::filesystem::path messages_file_path = generated_headers_path / "messages.h";
    generate_message_declarations(*registry, options, messages_file_path);

    std::filesystem::path messages_impl_file_path = generated_sources_path / "messages.cpp";
    generate_message_implementations(*registry, messages_impl_file_path);

    return 0;
}