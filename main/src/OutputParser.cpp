#include "ced/OutputParser.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>

namespace ced {

namespace {

std::string stripMarkdownCodeFences(std::string_view text) {
    std::size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start])) != 0) {
        ++start;
    }
    std::size_t end = text.size();
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }

    std::string_view trimmed = text.substr(start, end - start);
    if (trimmed.starts_with("```")) {
        const std::size_t firstNewline = trimmed.find('\n');
        if (firstNewline != std::string_view::npos) {
            trimmed = trimmed.substr(firstNewline + 1);
            if (trimmed.ends_with("```")) {
                trimmed = trimmed.substr(0, trimmed.size() - 3);
            }
        }
    }

    start = 0;
    while (start < trimmed.size() && std::isspace(static_cast<unsigned char>(trimmed[start])) != 0) {
        ++start;
    }
    end = trimmed.size();
    while (end > start && std::isspace(static_cast<unsigned char>(trimmed[end - 1])) != 0) {
        --end;
    }
    return std::string(trimmed.substr(start, end - start));
}

} // namespace

ParsedArtifacts OutputParser::parseGeminiResponse(std::string_view rawResponseJson) {
    ParsedArtifacts result;
    if (rawResponseJson.empty()) {
        result.errorMessage = "Empty API response body";
        return result;
    }

    nlohmann::json root;
    try {
        root = nlohmann::json::parse(rawResponseJson);
    } catch (const nlohmann::json::parse_error& ex) {
        result.errorMessage = std::string("Invalid API JSON response: ") + ex.what();
        return result;
    }

    if (root.contains("error") && root["error"].is_object()) {
        const auto& err = root["error"];
        const std::string msg = err.value("message", "Unknown API error");
        const int code = err.value("code", 0);
        result.errorMessage = "API error (" + std::to_string(code) + "): " + msg;
        return result;
    }

    if (!root.contains("candidates") || !root["candidates"].is_array() || root["candidates"].empty()) {
        result.errorMessage = "API response missing 'candidates'";
        return result;
    }

    const auto& candidate = root["candidates"][0];
    if (!candidate.contains("content") || !candidate["content"].contains("parts") ||
        !candidate["content"]["parts"].is_array() || candidate["content"]["parts"].empty()) {
        result.errorMessage = "API candidate missing 'content.parts'";
        return result;
    }

    std::string combinedText;
    for (const auto& part : candidate["content"]["parts"]) {
        if (part.is_object() && part.contains("text") && part["text"].is_string()) {
            combinedText += part["text"].get<std::string>();
        }
    }

    if (combinedText.empty()) {
        result.errorMessage = "API candidate 'parts' contained no text";
        return result;
    }

    const std::string cleaned = stripMarkdownCodeFences(combinedText);
    nlohmann::json payload;
    try {
        payload = nlohmann::json::parse(cleaned);
    } catch (const nlohmann::json::parse_error& ex) {
        result.errorMessage = std::string("Generated output is not valid JSON: ") + ex.what();
        return result;
    }

    if (!payload.is_object()) {
        result.errorMessage = "Generated JSON root must be an object";
        return result;
    }

    // Support direct keys ("file.info", ...), nested {"artifacts": {...}}, or {"file1": ...}.
    const nlohmann::json* container = &payload;
    if (payload.contains("artifacts") && payload["artifacts"].is_object()) {
        container = &payload["artifacts"];
    }

    static constexpr std::array<std::string_view, 4> kFallbackKeys = {
        "file1", "file2", "file3", "file4"
    };

    for (std::size_t i = 0; i < kArtifactNames.size(); ++i) {
        const std::string name(kArtifactNames[i]);
        const std::string fallback(kFallbackKeys[i]);

        if (container->contains(name)) {
            const auto& val = (*container)[name];
            result.artifacts[name] = val.is_string() ? val.get<std::string>() : val.dump(2);
        } else if (container->contains(fallback)) {
            const auto& val = (*container)[fallback];
            result.artifacts[name] = val.is_string() ? val.get<std::string>() : val.dump(2);
        } else {
            result.errorMessage = "Generated JSON missing required artifact '" + name + "'";
            return result;
        }
    }

    result.ok = true;
    return result;
}

} // namespace ced
