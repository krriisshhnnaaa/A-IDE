#pragma once

#include <array>
#include <map>
#include <string>
#include <string_view>

namespace ced {

struct ParsedArtifacts {
    bool ok = false;
    std::string errorMessage;
    std::map<std::string, std::string> artifacts;
};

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

}
