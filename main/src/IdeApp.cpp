#include "ced/IdeApp.hpp"
#include "ced/GeminiClient.hpp"
#include "ced/OutputParser.hpp"

#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace ced {

namespace {

std::string readWholeFile(const std::filesystem::path& p, std::string& errOut) {
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        errOut = "Cannot read file: " + p.string();
        return {};
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool writeWholeFile(const std::filesystem::path& p, const std::string& data, std::string& errOut) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (!out) {
        errOut = "Cannot write file: " + p.string();
        return false;
    }
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    if (!out.good()) {
        errOut = "Write failed for: " + p.string();
        return false;
    }
    return true;
}

bool shouldSkipEntry(const std::filesystem::path& p) {
    const std::string name = p.filename().string();
    return name == ".git" || name == "build" || name == "temp.json";
}

}

IdeApp::IdeApp(std::filesystem::path workspaceRoot,
               std::optional<std::filesystem::path> initialFile)
    : workspaceRoot_(std::move(workspaceRoot)) {
    apiConfig_ = ConfigManager::load(workspaceRoot_);
    std::snprintf(apiKeyBuf_, sizeof(apiKeyBuf_), "%s", apiConfig_.apiKey.c_str());
    std::snprintf(endpointBuf_, sizeof(endpointBuf_), "%s", apiConfig_.endpoint.c_str());
    std::snprintf(baseUrlBuf_, sizeof(baseUrlBuf_), "%s", apiConfig_.baseUrl.c_str());

    textEditor_.SetPalette(TextEditor::GetDarkPalette());
    textEditor_.SetLanguageDefinition(TextEditor::LanguageDefinition::CPlusPlus());
    textEditor_.SetShowWhitespaces(false);

    loadPrompts();
    loadExistingOutputs();

    if (initialFile.has_value()) {
        openFile(*initialFile);
    } else {
        const auto defaultSample = workspaceRoot_ / "main" / "src" / "main.cpp";
        std::error_code ec;
        if (std::filesystem::exists(defaultSample, ec)) {
            openFile(defaultSample);
        } else {
            statusText_ = "Ready. Open a file or create a new buffer.";
        }
    }
}

IdeApp::~IdeApp() {
    if (workerThread_.joinable()) {
        workerThread_.join();
    }
}

void IdeApp::render() {
    pollBackgroundGeneration();

    const ImGuiIO& io = ImGui::GetIO();
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) {
        saveCurrentFile();
    }

    if (textEditor_.IsTextChanged()) {
        isDirty_ = true;
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    constexpr ImGuiWindowFlags kRootFlags =
        ImGuiWindowFlags_MenuBar |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::Begin("CED IDE", nullptr, kRootFlags);
    renderMenuBar();
    renderToolbar();
    renderErrorBanner();

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float leftWidth = std::max(180.0f, avail.x * 0.20f);
    const float rightWidth = std::max(260.0f, avail.x * 0.34f);
    const float centerWidth = std::max(240.0f, avail.x - leftWidth - rightWidth - 2.0f * spacing);
    const float bodyHeight = std::max(120.0f, avail.y - 26.0f);

    renderFileBrowserPane(leftWidth, bodyHeight);
    ImGui::SameLine();
    renderEditorPane(centerWidth, bodyHeight);
    ImGui::SameLine();
    renderOutputPane(rightWidth, bodyHeight);

    ImGui::Separator();
    ImGui::TextUnformatted(statusText_.c_str());

    renderApiConfigModal();
    renderSaveAsModal();

    ImGui::End();
}

void IdeApp::renderMenuBar() {
    if (!ImGui::BeginMenuBar()) {
        return;
    }

    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New")) {
            newBuffer();
        }
        if (ImGui::MenuItem("Save", "Ctrl+S")) {
            saveCurrentFile();
        }
        if (ImGui::MenuItem("Save As...")) {
            std::snprintf(saveAsBuf_, sizeof(saveAsBuf_), "%s", currentFile_.string().c_str());
            showSaveAsModal_ = true;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Quit")) {
            shouldQuit_ = true;
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Edit")) {
        if (ImGui::MenuItem("Undo", nullptr, false, textEditor_.CanUndo())) {
            textEditor_.Undo();
        }
        if (ImGui::MenuItem("Redo", nullptr, false, textEditor_.CanRedo())) {
            textEditor_.Redo();
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Context")) {
        if (ImGui::MenuItem("Generate Context (:gen)", nullptr, false, !isGenerating_.load())) {
            triggerContextGeneration();
        }
        if (ImGui::MenuItem("Reload instructions.json & barebones.json")) {
            loadPrompts();
        }
        if (ImGui::MenuItem("API Key Config...")) {
            std::snprintf(apiKeyBuf_, sizeof(apiKeyBuf_), "%s", apiConfig_.apiKey.c_str());
            std::snprintf(endpointBuf_, sizeof(endpointBuf_), "%s", apiConfig_.endpoint.c_str());
            std::snprintf(baseUrlBuf_, sizeof(baseUrlBuf_), "%s", apiConfig_.baseUrl.c_str());
            showApiConfigModal_ = true;
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("View")) {
        if (ImGui::MenuItem("Dark Theme", nullptr, darkTheme_)) {
            darkTheme_ = true;
            textEditor_.SetPalette(TextEditor::GetDarkPalette());
        }
        if (ImGui::MenuItem("Light Theme", nullptr, !darkTheme_)) {
            darkTheme_ = false;
            textEditor_.SetPalette(TextEditor::GetLightPalette());
        }
        ImGui::EndMenu();
    }

    ImGui::EndMenuBar();
}

void IdeApp::renderToolbar() {
    if (ImGui::Button("Save")) {
        saveCurrentFile();
    }
    ImGui::SameLine();

    const bool generating = isGenerating_.load();
    if (generating) {
        ImGui::BeginDisabled();
    }
    if (ImGui::Button(generating ? "Generating..." : "Generate Context (:gen)")) {
        triggerContextGeneration();
    }
    if (generating) {
        ImGui::EndDisabled();
    }
    ImGui::SameLine();

    if (ImGui::Button("API Config")) {
        std::snprintf(apiKeyBuf_, sizeof(apiKeyBuf_), "%s", apiConfig_.apiKey.c_str());
        std::snprintf(endpointBuf_, sizeof(endpointBuf_), "%s", apiConfig_.endpoint.c_str());
        std::snprintf(baseUrlBuf_, sizeof(baseUrlBuf_), "%s", apiConfig_.baseUrl.c_str());
        showApiConfigModal_ = true;
    }
    ImGui::SameLine();

    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::InputTextWithHint("##cmdbar", "Command (:gen, :w, :q)", commandBuf_, sizeof(commandBuf_),
                                 ImGuiInputTextFlags_EnterReturnsTrue)) {
        const std::string cmd = commandBuf_;
        commandBuf_[0] = '\0';
        executeCommandBar(cmd);
    }
    ImGui::SameLine();

    const std::string label = currentFile_.empty()
        ? "[Untitled]"
        : currentFile_.filename().string() + (isDirty_ ? " [*]" : "");
    ImGui::TextUnformatted(label.c_str());

    ImGui::Separator();
}

void IdeApp::renderErrorBanner() {
    if (lastError_.empty()) {
        return;
    }
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(120, 28, 28, 230));
    ImGui::BeginChild("ErrorBanner", ImVec2(0.0f, 34.0f), true);
    ImGui::TextWrapped("Error: %s", lastError_.c_str());
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 70.0f);
    if (ImGui::SmallButton("Dismiss")) {
        lastError_.clear();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void IdeApp::renderFileBrowserPane(float width, float height) {
    ImGui::BeginChild("FileBrowser", ImVec2(width, height), true);
    ImGui::TextUnformatted("Workspace Files");
    ImGui::Separator();

    ImGui::SetNextItemWidth(width - 68.0f);
    ImGui::InputTextWithHint("##openpath", "Path...", openPathBuf_, sizeof(openPathBuf_));
    ImGui::SameLine();
    if (ImGui::Button("Open")) {
        if (openPathBuf_[0] != '\0') {
            std::filesystem::path p(openPathBuf_);
            if (p.is_relative()) {
                p = workspaceRoot_ / p;
            }
            openFile(p);
        }
    }

    ImGui::Separator();
    ImGui::BeginChild("TreeScroll", ImVec2(0.0f, 0.0f), false);
    renderDirectoryTree(workspaceRoot_);
    ImGui::EndChild();
    ImGui::EndChild();
}

void IdeApp::renderDirectoryTree(const std::filesystem::path& dir) {
    std::error_code ec;
    std::vector<std::filesystem::directory_entry> entries;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (!shouldSkipEntry(entry.path())) {
            entries.push_back(entry);
        }
    }
    if (ec) {
        return;
    }

    std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
        const bool aDir = a.is_directory();
        const bool bDir = b.is_directory();
        if (aDir != bDir) {
            return aDir > bDir;
        }
        return a.path().filename().string() < b.path().filename().string();
    });

    for (const auto& entry : entries) {
        const std::string name = entry.path().filename().string();
        if (entry.is_directory(ec)) {
            if (ImGui::TreeNode(name.c_str())) {
                renderDirectoryTree(entry.path());
                ImGui::TreePop();
            }
        } else {
            const bool selected = (!currentFile_.empty() && entry.path() == currentFile_);
            if (ImGui::Selectable(name.c_str(), selected)) {
                openFile(entry.path());
            }
        }
    }
}

void IdeApp::renderEditorPane(float width, float height) {
    ImGui::BeginChild("EditorPane", ImVec2(width, height), true);
    const auto cpos = textEditor_.GetCursorPosition();
    ImGui::Text("Editor (%s)  |  Ln %d, Col %d  |  %d lines",
                textEditor_.GetLanguageDefinition().mName.c_str(),
                cpos.mLine + 1,
                cpos.mColumn + 1,
                textEditor_.GetTotalLines());
    ImGui::Separator();
    textEditor_.Render("ImGuiColorTextEdit");
    ImGui::EndChild();
}

void IdeApp::renderOutputPane(float width, float height) {
    ImGui::BeginChild("OutputPane", ImVec2(width, height), true);
    if (ImGui::BeginTabBar("OutputTabs")) {
        for (const auto artifactName : OutputParser::kArtifactNames) {
            const std::string title(artifactName);
            if (ImGui::BeginTabItem(title.c_str())) {
                const auto it = outputFiles_.find(title);
                if (it == outputFiles_.end() || it->second.empty()) {
                    const std::string targetHint = currentFile_.empty()
                        ? "engg/<file>/"
                        : "engg/" + currentFile_.filename().string() + "/";
                    ImGui::TextWrapped("No %s generated in %s yet. Click 'Generate Context (:gen)' to create it.",
                                       title.c_str(), targetHint.c_str());
                } else {
                    ImGui::BeginChild(("Scroll_" + title).c_str(), ImVec2(0.0f, 0.0f), false,
                                      ImGuiWindowFlags_HorizontalScrollbar);
                    ImGui::TextUnformatted(it->second.c_str());
                    ImGui::EndChild();
                }
                ImGui::EndTabItem();
            }
        }

        if (ImGui::BeginTabItem("responses.json")) {
            const auto it = outputFiles_.find("responses.json");
            if (it == outputFiles_.end() || it->second.empty()) {
                ImGui::TextWrapped("No responses.json saved in engg/ yet.");
            } else {
                ImGui::BeginChild("Scroll_responses", ImVec2(0.0f, 0.0f), false,
                                  ImGuiWindowFlags_HorizontalScrollbar);
                ImGui::TextUnformatted(it->second.c_str());
                ImGui::EndChild();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Prompts")) {
            if (ImGui::Button("Reload Prompts")) {
                loadPrompts();
            }
            ImGui::Separator();
            ImGui::BeginChild("Scroll_Prompts", ImVec2(0.0f, 0.0f), false);
            ImGui::TextUnformatted("=== instructions.json ===");
            ImGui::TextWrapped("%s", instructionsText_.empty() ? "(missing)" : instructionsText_.c_str());
            ImGui::Separator();
            ImGui::TextUnformatted("=== barebones.json ===");
            ImGui::TextWrapped("%s", barebonesText_.empty() ? "(missing)" : barebonesText_.c_str());
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Logs")) {
            ImGui::BeginChild("Scroll_Logs", ImVec2(0.0f, 0.0f), false);
            for (const auto& l : logs_) {
                ImGui::TextWrapped("%s", l.c_str());
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
    ImGui::EndChild();
}

void IdeApp::renderApiConfigModal() {
    if (showApiConfigModal_) {
        ImGui::OpenPopup("API Key Configuration");
        showApiConfigModal_ = false;
    }

    if (ImGui::BeginPopupModal("API Key Configuration", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Configure Gemini API credentials (.env)");
        ImGui::Separator();

        const ImGuiInputTextFlags keyFlags = revealApiKey_ ? 0 : ImGuiInputTextFlags_Password;
        ImGui::SetNextItemWidth(420.0f);
        ImGui::InputText("API Key", apiKeyBuf_, sizeof(apiKeyBuf_), keyFlags);
        ImGui::SameLine();
        ImGui::Checkbox("Show", &revealApiKey_);

        ImGui::SetNextItemWidth(420.0f);
        ImGui::InputText("Endpoint", endpointBuf_, sizeof(endpointBuf_));

        ImGui::SetNextItemWidth(420.0f);
        ImGui::InputText("Base URL", baseUrlBuf_, sizeof(baseUrlBuf_));

        ImGui::Separator();
        if (ImGui::Button("Save to .env")) {
            apiConfig_.apiKey = apiKeyBuf_;
            apiConfig_.endpoint = endpointBuf_;
            apiConfig_.baseUrl = baseUrlBuf_;
            std::string err;
            if (ConfigManager::save(workspaceRoot_, apiConfig_, err)) {
                statusText_ = "Saved API configuration to .env";
                pushLog(statusText_);
                ImGui::CloseCurrentPopup();
            } else {
                setError(err);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Apply (Memory Only)")) {
            apiConfig_.apiKey = apiKeyBuf_;
            apiConfig_.endpoint = endpointBuf_;
            apiConfig_.baseUrl = baseUrlBuf_;
            statusText_ = "Updated API configuration in memory.";
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void IdeApp::renderSaveAsModal() {
    if (showSaveAsModal_) {
        ImGui::OpenPopup("Save File As");
        showSaveAsModal_ = false;
    }

    if (ImGui::BeginPopupModal("Save File As", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::SetNextItemWidth(420.0f);
        ImGui::InputText("File Path", saveAsBuf_, sizeof(saveAsBuf_));
        if (ImGui::Button("Save")) {
            std::filesystem::path target(saveAsBuf_);
            if (target.is_relative()) {
                target = workspaceRoot_ / target;
            }
            if (saveFileAs(target)) {
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

bool IdeApp::openFile(const std::filesystem::path& path) {
    std::string err;
    const std::string content = readWholeFile(path, err);
    if (!err.empty()) {
        setError(err);
        return false;
    }

    currentFile_ = path;
    configureLanguageForPath(path);
    textEditor_.SetText(content);
    isDirty_ = false;
    std::snprintf(openPathBuf_, sizeof(openPathBuf_), "%s", path.string().c_str());
    loadExistingOutputs();
    statusText_ = "Opened " + path.string();
    pushLog(statusText_);
    return true;
}

bool IdeApp::saveCurrentFile() {
    if (currentFile_.empty()) {
        showSaveAsModal_ = true;
        return false;
    }
    return saveFileAs(currentFile_);
}

bool IdeApp::saveFileAs(const std::filesystem::path& path) {
    std::string err;
    if (!writeWholeFile(path, textEditor_.GetText(), err)) {
        setError(err);
        return false;
    }
    currentFile_ = path;
    configureLanguageForPath(path);
    isDirty_ = false;
    loadExistingOutputs();
    statusText_ = "Saved " + path.string();
    pushLog(statusText_);
    return true;
}

void IdeApp::newBuffer() {
    currentFile_.clear();
    textEditor_.SetLanguageDefinition(TextEditor::LanguageDefinition::CPlusPlus());
    textEditor_.SetText("");
    isDirty_ = false;
    loadExistingOutputs();
    statusText_ = "New untitled buffer";
}

void IdeApp::configureLanguageForPath(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    if (ext == ".c") {
        textEditor_.SetLanguageDefinition(TextEditor::LanguageDefinition::C());
    } else if (ext == ".sql") {
        textEditor_.SetLanguageDefinition(TextEditor::LanguageDefinition::SQL());
    } else if (ext == ".lua") {
        textEditor_.SetLanguageDefinition(TextEditor::LanguageDefinition::Lua());
    } else if (ext == ".glsl" || ext == ".vert" || ext == ".frag") {
        textEditor_.SetLanguageDefinition(TextEditor::LanguageDefinition::GLSL());
    } else {
        textEditor_.SetLanguageDefinition(TextEditor::LanguageDefinition::CPlusPlus());
    }
}

void IdeApp::loadPrompts() {
    std::string err1;
    instructionsText_ = readWholeFile(workspaceRoot_ / "instructions.json", err1);
    if (!err1.empty()) {
        pushLog(err1);
    }
    std::string err2;
    barebonesText_ = readWholeFile(workspaceRoot_ / "barebones.json", err2);
    if (!err2.empty()) {
        pushLog(err2);
    }
}

void IdeApp::loadExistingOutputs() {
    for (const auto name : OutputParser::kArtifactNames) {
        outputFiles_.erase(std::string(name));
    }

    const auto enggDir = workspaceRoot_ / "engg";
    std::error_code ec;
    if (!std::filesystem::exists(enggDir, ec)) {
        return;
    }

    if (!currentFile_.empty()) {
        const auto fileOutputDir = enggDir / currentFile_.filename();
        if (std::filesystem::exists(fileOutputDir, ec)) {
            for (const auto name : OutputParser::kArtifactNames) {
                const auto p = fileOutputDir / name;
                if (std::filesystem::exists(p, ec)) {
                    std::string err;
                    outputFiles_[std::string(name)] = readWholeFile(p, err);
                }
            }
        }
    }

    const auto respPath = enggDir / "responses.json";
    if (std::filesystem::exists(respPath, ec)) {
        std::string err;
        outputFiles_["responses.json"] = readWholeFile(respPath, err);
    }
}

void IdeApp::executeCommandBar(const std::string& rawCmd) {
    std::string cmd = rawCmd;
    while (!cmd.empty() && std::isspace(static_cast<unsigned char>(cmd.front())) != 0) {
        cmd.erase(cmd.begin());
    }
    while (!cmd.empty() && std::isspace(static_cast<unsigned char>(cmd.back())) != 0) {
        cmd.pop_back();
    }

    if (cmd == ":gen" || cmd == "gen") {
        triggerContextGeneration();
    } else if (cmd == ":w" || cmd == "w") {
        saveCurrentFile();
    } else if (cmd == ":q" || cmd == "q") {
        shouldQuit_ = true;
    } else if (!cmd.empty()) {
        setError("Unknown command: " + cmd + " (supported: :gen, :w, :q)");
    }
}

void IdeApp::triggerContextGeneration() {
    if (isGenerating_.load()) {
        return;
    }
    if (currentFile_.empty()) {
        setError("Open or save a file before running :gen.");
        return;
    }
    if (isDirty_ && !saveCurrentFile()) {
        return;
    }

    if (workerThread_.joinable()) {
        workerThread_.join();
    }

    lastError_.clear();
    isGenerating_.store(true);
    statusText_ = "Running :gen on " + currentFile_.filename().string() + "...";
    pushLog(statusText_);

    const auto root = workspaceRoot_;
    const auto target = currentFile_;
    const auto cfg = apiConfig_;

    workerThread_ = std::thread([this, root, target, cfg]() {
        CurlGeminiTransport transport;
        GenerationResult res = ContextGenerator::generate(root, target, cfg, transport);
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            pendingResult_ = std::move(res);
        }
        isGenerating_.store(false);
    });
}

void IdeApp::pollBackgroundGeneration() {
    std::optional<GenerationResult> finished;
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        if (pendingResult_.has_value()) {
            finished = std::move(pendingResult_);
            pendingResult_.reset();
        }
    }

    if (!finished.has_value()) {
        return;
    }

    for (const auto& l : finished->logs) {
        pushLog(l);
    }

    loadExistingOutputs();
    if (finished->ok && (currentFile_.empty() || finished->artifactDir.filename() == currentFile_.filename())) {
        for (const auto& [name, content] : finished->artifacts) {
            outputFiles_[name] = content;
        }
    }

    if (finished->ok) {
        const std::string dirLabel = finished->artifactDir.empty()
            ? "engg/"
            : "engg/" + finished->artifactDir.filename().string() + "/";
        statusText_ = "Context generated successfully in " + dirLabel;
    } else {
        setError(finished->errorMessage);
        statusText_ = "Context generation failed.";
    }
}

void IdeApp::pushLog(const std::string& line) {
    logs_.push_back(line);
}

void IdeApp::setError(const std::string& err) {
    lastError_ = err;
    pushLog("ERROR: " + err);
}

}
