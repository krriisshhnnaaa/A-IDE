#pragma once

#include <filesystem>
#include <string>

namespace ced {

struct ApiConfig {
    std::string apiKey;
    std::string endpoint = "gemini-3-flash-preview";
    std::string baseUrl = "https://generativelanguage.googleapis.com/v1beta/models";
};

/**
 * Loads and persists API configuration (.env / environment variables)
 * without hardcoding credentials in source code.
 */
class ConfigManager {
public:
    static ApiConfig load(const std::filesystem::path& workspaceRoot);
    static bool save(const std::filesystem::path& workspaceRoot,
                     const ApiConfig& config,
                     std::string& errorOut);
    static std::string buildRequestUrl(const ApiConfig& config);
};

} // namespace ced
