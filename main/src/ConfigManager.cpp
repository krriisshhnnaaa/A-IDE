#include "ced/ConfigManager.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace ced {

namespace {

std::string trim(std::string_view sv) {
    std::size_t start = 0;
    while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start])) != 0) {
        ++start;
    }
    std::size_t end = sv.size();
    while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1])) != 0) {
        --end;
    }
    return std::string(sv.substr(start, end - start));
}

std::string stripQuotes(std::string s) {
    if (s.size() >= 2 &&
        ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
        return s.substr(1, s.size() - 2);
    }
    return s;
}

void parseAgyInfoFallback(const std::filesystem::path& agyInfoPath, ApiConfig& cfg) {
    std::ifstream in(agyInfoPath);
    if (!in) {
        return;
    }
    std::string line;
    while (std::getline(in, line)) {
        const std::string trimmed = trim(line);
        const std::size_t eq = trimmed.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = trim(trimmed.substr(0, eq));
        const std::string val = stripQuotes(trim(trimmed.substr(eq + 1)));
        if (cfg.apiKey.empty() && (key == "API KEY" || key == "API_KEY" || key == "GEMINI_API_KEY") && !val.empty()) {
            cfg.apiKey = val;
        } else if (key == "use endpoint" && !val.empty()) {
            cfg.endpoint = val;
        }
    }
}

} // namespace

ApiConfig ConfigManager::load(const std::filesystem::path& workspaceRoot) {
    ApiConfig cfg;

    if (const char* envKey = std::getenv("GEMINI_API_KEY")) {
        if (*envKey != '\0') {
            cfg.apiKey = envKey;
        }
    }
    if (cfg.apiKey.empty()) {
        if (const char* envKey = std::getenv("API_KEY")) {
            cfg.apiKey = envKey;
        }
    }
    if (const char* envEndpoint = std::getenv("GEMINI_ENDPOINT")) {
        if (*envEndpoint != '\0') {
            cfg.endpoint = envEndpoint;
        }
    }
    if (const char* envBase = std::getenv("GEMINI_BASE_URL")) {
        if (*envBase != '\0') {
            cfg.baseUrl = envBase;
        }
    }

    const auto envFile = workspaceRoot / ".env";
    if (std::ifstream in(envFile); in) {
        std::string line;
        while (std::getline(in, line)) {
            const std::string trimmed = trim(line);
            if (trimmed.empty() || trimmed.front() == '#') {
                continue;
            }
            const std::size_t eq = trimmed.find('=');
            if (eq == std::string::npos) {
                continue;
            }
            const std::string key = trim(trimmed.substr(0, eq));
            const std::string val = stripQuotes(trim(trimmed.substr(eq + 1)));

            if ((key == "GEMINI_API_KEY" || key == "API_KEY") && !val.empty()) {
                cfg.apiKey = val;
            } else if (key == "GEMINI_ENDPOINT" && !val.empty()) {
                cfg.endpoint = val;
            } else if (key == "GEMINI_BASE_URL" && !val.empty()) {
                cfg.baseUrl = val;
            }
        }
    }

    if (cfg.apiKey.empty()) {
        parseAgyInfoFallback(workspaceRoot / "agy.info", cfg);
    }

    return cfg;
}

bool ConfigManager::save(const std::filesystem::path& workspaceRoot,
                         const ApiConfig& config,
                         std::string& errorOut) {
    const auto envFile = workspaceRoot / ".env";
    std::ofstream out(envFile, std::ios::trunc);
    if (!out) {
        errorOut = "Failed to open .env for writing: " + envFile.string();
        return false;
    }

    out << "GEMINI_API_KEY = \"" << config.apiKey << "\"\n";
    out << "GEMINI_ENDPOINT = \"" << config.endpoint << "\"\n";
    out << "GEMINI_BASE_URL = \"" << config.baseUrl << "\"\n";

    if (!out.good()) {
        errorOut = "Failed writing configuration to .env";
        return false;
    }
    return true;
}

std::string ConfigManager::buildRequestUrl(const ApiConfig& config) {
    std::string base = config.baseUrl;
    while (!base.empty() && base.back() == '/') {
        base.pop_back();
    }
    return base + "/" + config.endpoint + ":generateContent";
}

} // namespace ced
