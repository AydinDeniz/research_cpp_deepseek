#include <iostream>
#include <sstream>
#include <regex>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

struct Configuration {
    int timeout;
    int max_connections;
    std::string server_ip;
    bool enabled;
};

// Custom exception for validation errors
class ConfigValidationError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

void validate_config(const json& config) {
    // Check required fields
    const std::vector<std::string> required_fields = {
        "timeout", "max_connections", "server_ip", "enabled"
    };

    for (const auto& field : required_fields) {
        if (!config.contains(field)) {
            throw ConfigValidationError("Missing required field: " + field);
        }
    }

    // Validate field types
    if (!config["timeout"].is_number_integer() || config["timeout"] <= 0) {
        throw ConfigValidationError("Invalid timeout value");
    }

    if (!config["max_connections"].is_number_integer() || config["max_connections"] <= 0) {
        throw ConfigValidationError("Invalid max_connections value");
    }

    if (!config["server_ip"].is_string()) {
        throw ConfigValidationError("server_ip must be a string");
    }

    if (!config["enabled"].is_boolean()) {
        throw ConfigValidationError("enabled must be a boolean");
    }

    // Validate IP address format
    std::regex ipv4_regex(
        R"(^((25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\.){3}(25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)$)"
    );
    
    if (!std::regex_match(config["server_ip"].get<std::string>(), ipv4_regex)) {
        throw ConfigValidationError("Invalid IPv4 address format");
    }
}

Configuration parse_config(std::istream& stream) {
    try {
        // Read entire stream into JSON object
        json config;
        stream >> config;

        // Validate configuration
        validate_config(config);

        // Convert to struct
        return {
            config["timeout"].get<int>(),
            config["max_connections"].get<int>(),
            config["server_ip"].get<std::string>(),
            config["enabled"].get<bool>()
        };
    }
    catch (const json::exception& e) {
        throw ConfigValidationError("JSON parsing error: " + std::string(e.what()));
    }
}

// Example usage with network stream
int main() {
    // Simulate network stream input
    std::stringstream network_stream(R"({
        "timeout": 30,
        "max_connections": 100,
        "server_ip": "192.168.1.100",
        "enabled": true
    })");

    try {
        Configuration config = parse_config(network_stream);
        std::cout << "Valid configuration loaded:\n"
                  << "Timeout: " << config.timeout << "s\n"
                  << "Max connections: " << config.max_connections << "\n"
                  << "Server IP: " << config.server_ip << "\n"
                  << "Enabled: " << std::boolalpha << config.enabled << std::endl;
    }
    catch (const ConfigValidationError& e) {
        std::cerr << "Configuration error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
// JSON Schema validation example
const json schema = R"({
    "type": "object",
    "properties": {
        "timeout": {"type": "integer", "minimum": 1},
        "max_connections": {"type": "integer", "minimum": 1},
        "server_ip": {"type": "string", "format": "ipv4"},
        "enabled": {"type": "boolean"}
    },
    "required": ["timeout", "max_connections", "server_ip", "enabled"]
})"_json;

void validate_with_schema(const json& config) {
    json_validator validator;
    validator.set_root_schema(schema);
    
    try {
        validator.validate(config);
    }
    catch (const std::exception& e) {
        throw ConfigValidationError(e.what());
    }
}