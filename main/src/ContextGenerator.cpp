#include "ced/ContextGenerator.hpp"
#include "ced/OutputParser.hpp"

#include <nlohmann/json.hpp>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

namespace ced {

namespace {

class TempFileGuard {
public:
    explicit TempFileGuard(std::filesystem::path path) : path_(std::move(path)) {}
    ~TempFileGuard() {
        std::error_code ec;
        std::filesystem::remove(path_, ec);
    }

    TempFileGuard(const TempFileGuard&) = delete;
    TempFileGuard& operator=(const TempFileGuard&) = delete;

private:
    std::filesystem::path path_;
};

bool readFileText(const std::filesystem::path& path, std::string& out, std::string& errOut) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        errOut = "Failed to open file: " + path.string();
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

bool writeFileText(const std::filesystem::path& path, std::string_view content, std::string& errOut) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        errOut = "Failed to open file for writing: " + path.string();
        return false;
    }
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (!out.good()) {
        errOut = "Write error while writing: " + path.string();
        return false;
    }
    return true;
}

bool runJqToTempJson(const std::filesystem::path& targetFile,
                     const std::filesystem::path& tempJsonPath,
                     std::string& errOut) {
    int errPipe[2]{-1, -1};
    if (::pipe(errPipe) != 0) {
        errOut = std::string("Failed to create pipe for jq: ") + std::strerror(errno);
        return false;
    }

    const pid_t pid = ::fork();
    if (pid < 0) {
        ::close(errPipe[0]);
        ::close(errPipe[1]);
        errOut = std::string("Failed to fork jq process: ") + std::strerror(errno);
        return false;
    }

    if (pid == 0) {
        ::close(errPipe[0]);

        const int outFd = ::open(tempJsonPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (outFd < 0) {
            const char* msg = "Failed to open temp.json for jq stdout\n";
            (void)::write(errPipe[1], msg, std::strlen(msg));
            ::_exit(126);
        }
        ::dup2(outFd, STDOUT_FILENO);
        ::close(outFd);

        ::dup2(errPipe[1], STDERR_FILENO);
        ::close(errPipe[1]);

        const std::string targetStr = targetFile.string();
        char* const argv[] = {
            const_cast<char*>("jq"),
            const_cast<char*>("-Rs"),
            const_cast<char*>("{content: .}"),
            const_cast<char*>(targetStr.c_str()),
            nullptr
        };
        ::execvp("jq", argv);
        const char* execMsg = "Failed to execute 'jq' (is jq installed?)\n";
        (void)::write(STDERR_FILENO, execMsg, std::strlen(execMsg));
        ::_exit(127);
    }

    ::close(errPipe[1]);
    std::string jqStderr;
    char buf[512];
    ssize_t n = 0;
    while ((n = ::read(errPipe[0], buf, sizeof(buf))) > 0) {
        jqStderr.append(buf, static_cast<std::size_t>(n));
    }
    ::close(errPipe[0]);

    int status = 0;
    while (::waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            errOut = std::string("waitpid failed for jq: ") + std::strerror(errno);
            return false;
        }
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        const int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
        errOut = "jq exited with status " + std::to_string(code);
        if (!jqStderr.empty()) {
            errOut += ": " + jqStderr;
        }
        return false;
    }

    return true;
}

}

GenerationResult ContextGenerator::generate(
    const std::filesystem::path& workspaceRoot,
    const std::filesystem::path& targetFile,
    const ApiConfig& config,
    IGeminiTransport& transport) {
    GenerationResult result;

    std::error_code ec;
    if (targetFile.empty() || !std::filesystem::exists(targetFile, ec)) {
        result.errorMessage = "Target source file does not exist: " + targetFile.string();
        return result;
    }

    if (config.apiKey.empty()) {
        result.errorMessage = "API_KEY is empty. Configure it in .env or API Key Config.";
        return result;
    }
    if (config.endpoint.empty()) {
        result.errorMessage = "API endpoint/model is empty.";
        return result;
    }

    const auto instructionsPath = workspaceRoot / "instructions.json";
    const auto barebonesPath = workspaceRoot / "barebones.json";

    std::string instructionsRaw;
    std::string barebonesRaw;
    if (!readFileText(instructionsPath, instructionsRaw, result.errorMessage)) {
        return result;
    }
    if (!readFileText(barebonesPath, barebonesRaw, result.errorMessage)) {
        return result;
    }

    nlohmann::json instructionsJson;
    nlohmann::json barebonesJson;
    try {
        instructionsJson = nlohmann::json::parse(instructionsRaw);
        barebonesJson = nlohmann::json::parse(barebonesRaw);
    } catch (const nlohmann::json::parse_error& ex) {
        result.errorMessage = std::string("Invalid instructions/barebones JSON: ") + ex.what();
        return result;
    }

    const auto tempJsonPath = workspaceRoot / "temp.json";
    TempFileGuard tempGuard(tempJsonPath);

    result.logs.push_back("Step 1: Running jq -Rs '{content: .}' " + targetFile.string() + " > temp.json");
    if (!runJqToTempJson(targetFile, tempJsonPath, result.errorMessage)) {
        return result;
    }

    std::string tempJsonRaw;
    if (!readFileText(tempJsonPath, tempJsonRaw, result.errorMessage)) {
        return result;
    }

    nlohmann::json requestPayload;
    try {
        const nlohmann::json tempObj = nlohmann::json::parse(tempJsonRaw);
        nlohmann::json combinedInput = {
            {"source_file", targetFile.filename().string()},
            {"temp.json", tempObj},
            {"instructions.json", std::move(instructionsJson)},
            {"barebones.json", std::move(barebonesJson)}
        };

        const std::string instructionText =
            "Follow instructions.json and barebones.json strictly. "
            "Return a single valid JSON object containing exactly four top-level keys: "
            "\"file.info\", \"meta.file.info\", \"gotcha.file.context\", and \"agent.context\". "
            "Input bundle:\n" +
            combinedInput.dump(2);

        requestPayload = {
            {"contents", nlohmann::json::array({
                {
                    {"parts", nlohmann::json::array({
                        {{"text", instructionText}}
                    })}
                }
            })}
        };
    } catch (const std::exception& ex) {
        result.errorMessage = std::string("Failed building API request JSON: ") + ex.what();
        return result;
    }

    result.logs.push_back("Step 2: Sending POST request to endpoint '" + config.endpoint + "'");
    const std::string url = ConfigManager::buildRequestUrl(config);
    const HttpResponse httpResp = transport.postJson(url, config.apiKey, requestPayload.dump());

    if (!httpResp.transportError.empty()) {
        result.errorMessage = "HTTP transport error: " + httpResp.transportError;
        return result;
    }

    const auto enggDir = workspaceRoot / "engg";
    std::filesystem::create_directories(enggDir, ec);
    if (ec) {
        result.errorMessage = "Failed to create engg directory: " + ec.message();
        return result;
    }

    result.responsesPath = enggDir / "responses.json";
    if (!httpResp.body.empty()) {
        std::string writeErr;
        if (!writeFileText(result.responsesPath, httpResp.body, writeErr)) {
            result.errorMessage = writeErr;
            return result;
        }
        result.logs.push_back("Step 3: Saved raw response to " + result.responsesPath.string());
    }

    if (httpResp.statusCode < 200 || httpResp.statusCode >= 300) {
        ParsedArtifacts errCheck = OutputParser::parseGeminiResponse(httpResp.body);
        if (!errCheck.errorMessage.empty()) {
            result.errorMessage = "HTTP " + std::to_string(httpResp.statusCode) + " - " + errCheck.errorMessage;
        } else {
            result.errorMessage = "HTTP request failed with status " + std::to_string(httpResp.statusCode);
        }
        return result;
    }

    ParsedArtifacts parsed = OutputParser::parseGeminiResponse(httpResp.body);
    if (!parsed.ok) {
        result.errorMessage = parsed.errorMessage;
        return result;
    }

    const std::string fileDirName = targetFile.filename().string();
    const auto fileOutputDir = enggDir / fileDirName;
    std::filesystem::create_directories(fileOutputDir, ec);
    if (ec) {
        result.errorMessage =
            "Failed to create output directory '" + fileOutputDir.string() + "': " + ec.message();
        return result;
    }
    result.artifactDir = fileOutputDir;
    result.logs.push_back("Created output directory: " + fileOutputDir.string());

    for (const auto& [name, content] : parsed.artifacts) {
        const auto artifactPath = fileOutputDir / name;
        if (!writeFileText(artifactPath, content + "\n", result.errorMessage)) {
            return result;
        }
        result.logs.push_back("Saved artifact: " + artifactPath.string());
    }

    result.artifacts = std::move(parsed.artifacts);
    result.logs.push_back("Cleaned up temp.json");
    result.ok = true;
    return result;
}

}
