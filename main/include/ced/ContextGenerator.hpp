#pragma once

#include "ced/ConfigManager.hpp"
#include "ced/GeminiClient.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace ced {

struct GenerationResult {
    bool ok = false;
    std::string errorMessage;
    std::filesystem::path responsesPath;
    std::filesystem::path artifactDir;
    std::map<std::string, std::string> artifacts;
    std::vector<std::string> logs;
};

class ContextGenerator {
public:
    static GenerationResult generate(
        const std::filesystem::path& workspaceRoot,
        const std::filesystem::path& targetFile,
        const ApiConfig& config,
        IGeminiTransport& transport);
};

}
