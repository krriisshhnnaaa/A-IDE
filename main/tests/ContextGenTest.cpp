#include "ced/ConfigManager.hpp"
#include "ced/ContextGenerator.hpp"
#include "ced/GeminiClient.hpp"
#include "ced/OutputParser.hpp"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>

namespace ced {
namespace {

class MockGeminiTransport final : public IGeminiTransport {
public:
    HttpResponse nextResponse;
    std::string lastUrl;
    std::string lastApiKey;
    std::string lastBody;

    HttpResponse postJson(const std::string& url,
                          const std::string& apiKey,
                          const std::string& jsonBody) override {
        lastUrl = url;
        lastApiKey = apiKey;
        lastBody = jsonBody;
        return nextResponse;
    }
};

class ScopedTempDir {
public:
    ScopedTempDir() {
        path_ = std::filesystem::temp_directory_path() / "ced_context_gen_test_ws";
        std::filesystem::remove_all(path_);
        std::filesystem::create_directories(path_);
    }
    ~ScopedTempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }
    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

void writeText(const std::filesystem::path& p, std::string_view text) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::string readText(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

TEST(ConfigManagerTest, LoadsAndSavesEnvFile) {
    ScopedTempDir dir;
    writeText(dir.path() / ".env", "\nAPI_KEY = \"test-key-123\"\n");

    const ApiConfig loaded = ConfigManager::load(dir.path());
    EXPECT_EQ(loaded.apiKey, "test-key-123");
    EXPECT_EQ(loaded.endpoint, "gemini-3-flash-preview");
    EXPECT_EQ(
        ConfigManager::buildRequestUrl(loaded),
        "https://generativelanguage.googleapis.com/v1beta/models/gemini-3-flash-preview:generateContent");

    ApiConfig updated = loaded;
    updated.apiKey = "updated-key";
    std::string err;
    ASSERT_TRUE(ConfigManager::save(dir.path(), updated, err));
    EXPECT_EQ(ConfigManager::load(dir.path()).apiKey, "updated-key");
}

TEST(ConfigManagerTest, FallsBackToAgyInfoWhenEnvMissing) {
    ScopedTempDir dir;
    writeText(dir.path() / "agy.info",
              "API KEY CONFIG {\nAPI KEY = 'agy-fallback-key'\nuse endpoint = gemini-3-flash-preview\n}\n");

    const ApiConfig loaded = ConfigManager::load(dir.path());
    EXPECT_EQ(loaded.apiKey, "agy-fallback-key");
    EXPECT_EQ(loaded.endpoint, "gemini-3-flash-preview");
}

TEST(OutputParserTest, ParsesFencedAndDirectJsonResponses) {
    const nlohmann::json inner = {
        {"file.info", {{"language", "C++"}}},
        {"meta.file.info", {{"dependencies", {"curl"}}}},
        {"gotcha.file.context", {{"warnings", {"none"}}}},
        {"agent.context", {{"modification_guidance", "keep clean"}}}
    };

    const nlohmann::json geminiResp = {
        {"candidates", nlohmann::json::array({
            {
                {"content", {
                    {"parts", nlohmann::json::array({
                        {{"text", "```json\n" + inner.dump(2) + "\n```"}}
                    })}
                }}
            }
        })}
    };

    const ParsedArtifacts parsed = OutputParser::parseGeminiResponse(geminiResp.dump());
    ASSERT_TRUE(parsed.ok) << parsed.errorMessage;
    EXPECT_EQ(parsed.artifacts.size(), 4u);
    EXPECT_NE(parsed.artifacts.at("file.info").find("C++"), std::string::npos);
    EXPECT_NE(parsed.artifacts.at("agent.context").find("keep clean"), std::string::npos);
}

TEST(OutputParserTest, ReportsApiErrorsAndMalformedJson) {
    const ParsedArtifacts apiErr = OutputParser::parseGeminiResponse(
        R"({"error":{"code":403,"message":"Invalid API key"}})");
    EXPECT_FALSE(apiErr.ok);
    EXPECT_NE(apiErr.errorMessage.find("Invalid API key"), std::string::npos);

    const ParsedArtifacts badJson = OutputParser::parseGeminiResponse("{not json");
    EXPECT_FALSE(badJson.ok);
}

TEST(ContextGeneratorTest, ExecutesJqSendsBundleSavesEnggAndDeletesTempJson) {
    ScopedTempDir dir;
    const auto srcFile = dir.path() / "sample.cpp";
    writeText(srcFile, "int add(int a, int b) {\n    return a + b;\n}\n");
    writeText(dir.path() / "instructions.json", R"({"prompt":"analyze"})");
    writeText(dir.path() / "barebones.json", R"({"file1":{"name":"file.info"}})");

    const nlohmann::json generatedArtifacts = {
        {"file.info", {{"language", "C++"}, {"role", "math helper"}}},
        {"meta.file.info", {{"architectural_role", "pure function"}}},
        {"gotcha.file.context", {{"assumptions", {"no overflow"}}}},
        {"agent.context", {{"modification_guidance", "preserve signature"}}}
    };
    const nlohmann::json fakeApiResponse = {
        {"candidates", nlohmann::json::array({
            {
                {"content", {
                    {"parts", nlohmann::json::array({
                        {{"text", generatedArtifacts.dump()}}
                    })}
                }}
            }
        })}
    };

    MockGeminiTransport transport;
    transport.nextResponse = HttpResponse{200, fakeApiResponse.dump(), ""};

    ApiConfig cfg;
    cfg.apiKey = "unit-test-key";
    cfg.endpoint = "gemini-3-flash-preview";

    const GenerationResult res = ContextGenerator::generate(dir.path(), srcFile, cfg, transport);
    ASSERT_TRUE(res.ok) << res.errorMessage;

    EXPECT_FALSE(std::filesystem::exists(dir.path() / "temp.json"));

    EXPECT_EQ(transport.lastUrl,
              "https://generativelanguage.googleapis.com/v1beta/models/gemini-3-flash-preview:generateContent");
    EXPECT_EQ(transport.lastApiKey, "unit-test-key");

    const nlohmann::json reqJson = nlohmann::json::parse(transport.lastBody);
    ASSERT_TRUE(reqJson.contains("contents"));
    EXPECT_FALSE(reqJson.contains("generationConfig"));
    ASSERT_EQ(reqJson["contents"].size(), 1u);
    EXPECT_FALSE(reqJson["contents"][0].contains("role"));
    ASSERT_TRUE(reqJson["contents"][0].contains("parts"));
    ASSERT_EQ(reqJson["contents"][0]["parts"].size(), 1u);
    const std::string sentText = reqJson["contents"][0]["parts"][0]["text"].get<std::string>();
    EXPECT_NE(sentText.find("int add(int a, int b)"), std::string::npos);
    EXPECT_NE(sentText.find("instructions.json"), std::string::npos);
    EXPECT_NE(sentText.find("barebones.json"), std::string::npos);

    EXPECT_TRUE(std::filesystem::exists(dir.path() / "engg" / "responses.json"));
    const auto fileOutputDir = dir.path() / "engg" / "sample.cpp";
    EXPECT_EQ(res.artifactDir, fileOutputDir);
    EXPECT_TRUE(std::filesystem::is_directory(fileOutputDir));
    for (const auto name : OutputParser::kArtifactNames) {
        const auto p = fileOutputDir / name;
        EXPECT_TRUE(std::filesystem::exists(p)) << p.string();
        EXPECT_FALSE(readText(p).empty());
        EXPECT_FALSE(std::filesystem::exists(dir.path() / "engg" / name));
    }
}

TEST(ContextGeneratorTest, CleansUpTempJsonOnApiFailure) {
    ScopedTempDir dir;
    const auto srcFile = dir.path() / "sample.cpp";
    writeText(srcFile, "int main() { return 0; }\n");
    writeText(dir.path() / "instructions.json", R"({"prompt":"analyze"})");
    writeText(dir.path() / "barebones.json", R"({"file1":{"name":"file.info"}})");

    MockGeminiTransport transport;
    transport.nextResponse = HttpResponse{401, R"({"error":{"code":401,"message":"Unauthorized"}})", ""};

    ApiConfig cfg;
    cfg.apiKey = "bad-key";

    const GenerationResult res = ContextGenerator::generate(dir.path(), srcFile, cfg, transport);
    EXPECT_FALSE(res.ok);
    EXPECT_NE(res.errorMessage.find("Unauthorized"), std::string::npos);
    EXPECT_FALSE(std::filesystem::exists(dir.path() / "temp.json"));
    EXPECT_TRUE(std::filesystem::exists(dir.path() / "engg" / "responses.json"));
    EXPECT_FALSE(std::filesystem::exists(dir.path() / "engg" / "sample.cpp"));
}

TEST(ContextGeneratorTest, SeparatesArtifactsByTargetFilename) {
    ScopedTempDir dir;
    const auto alphaFile = dir.path() / "alpha.cpp";
    const auto betaFile = dir.path() / "beta.cpp";
    writeText(alphaFile, "int alpha() { return 1; }\n");
    writeText(betaFile, "int beta() { return 2; }\n");
    writeText(dir.path() / "instructions.json", R"({"prompt":"analyze"})");
    writeText(dir.path() / "barebones.json", R"({"file1":{"name":"file.info"}})");

    auto makeResponse = [](const std::string& role) {
        const nlohmann::json artifacts = {
            {"file.info", {{"language", "C++"}, {"role", role}}},
            {"meta.file.info", {{"architectural_role", role}}},
            {"gotcha.file.context", {{"assumptions", {role}}}},
            {"agent.context", {{"modification_guidance", role}}}
        };
        return nlohmann::json{
            {"candidates", nlohmann::json::array({
                {
                    {"content", {
                        {"parts", nlohmann::json::array({
                            {{"text", artifacts.dump()}}
                        })}
                    }}
                }
            })}
        }.dump();
    };

    MockGeminiTransport transport;
    ApiConfig cfg;
    cfg.apiKey = "unit-test-key";
    cfg.endpoint = "gemini-3-flash-preview";

    transport.nextResponse = HttpResponse{200, makeResponse("alpha-role"), ""};
    const GenerationResult resAlpha = ContextGenerator::generate(dir.path(), alphaFile, cfg, transport);
    ASSERT_TRUE(resAlpha.ok) << resAlpha.errorMessage;

    transport.nextResponse = HttpResponse{200, makeResponse("beta-role"), ""};
    const GenerationResult resBeta = ContextGenerator::generate(dir.path(), betaFile, cfg, transport);
    ASSERT_TRUE(resBeta.ok) << resBeta.errorMessage;

    EXPECT_EQ(resAlpha.artifactDir, dir.path() / "engg" / "alpha.cpp");
    EXPECT_EQ(resBeta.artifactDir, dir.path() / "engg" / "beta.cpp");
    for (const auto name : OutputParser::kArtifactNames) {
        const auto pAlpha = dir.path() / "engg" / "alpha.cpp" / name;
        const auto pBeta = dir.path() / "engg" / "beta.cpp" / name;
        EXPECT_TRUE(std::filesystem::exists(pAlpha)) << pAlpha.string();
        EXPECT_TRUE(std::filesystem::exists(pBeta)) << pBeta.string();
        EXPECT_NE(readText(pAlpha).find("alpha-role"), std::string::npos);
        EXPECT_NE(readText(pBeta).find("beta-role"), std::string::npos);
    }
}

}
}
