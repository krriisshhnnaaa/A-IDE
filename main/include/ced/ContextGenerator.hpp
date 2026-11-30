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
    std::map<std::string, std::string> artifacts;
    std::vector<std::string> logs;
};

/**
 * Executes the :gen workflow defined in agy.info:
 *   1. Runs `jq -Rs '{content: .}' <file> > temp.json`
 *   2. Combines temp.json + barebones.json + instructions.json into Gemini API payload
 *   3. Saves response to engg/responses.json and parsed artifacts to engg/
 *   4. Always deletes temp.json via RAII guard
 */
class ContextGenerator {
public:
    static GenerationResult generate(
        const std::filesystem::path& workspaceRoot,
        const std::filesystem::path& targetFile,
        const ApiConfig& config,
        IGeminiTransport& transport);
};

} // namespace ced
