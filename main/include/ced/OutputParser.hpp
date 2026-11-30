#pragma once

#include <array>
#include <map>
#include <string>
#include <string_view>

namespace ced {

struct ParsedArtifacts {
    bool ok = false;
    std::string errorMessage;
    // Map of artifact filename (file.info, meta.file.info, gotcha.file.context, agent.context)
    // to pretty-printed JSON text.
    std::map<std::string, std::string> artifacts;
};

/**
 * Parses Gemini generateContent JSON responses and extracts the four
 * required contextual artifacts specified by instructions.json / barebones.json.
 */
class OutputParser {
public:
    static constexpr std::array<std::string_view, 4> kArtifactNames = {
        "file.info",
        "meta.file.info",
        "gotcha.file.context",
        "agent.context"
    };

    static ParsedArtifacts parseGeminiResponse(std::string_view rawResponseJson);
};

} // namespace ced
