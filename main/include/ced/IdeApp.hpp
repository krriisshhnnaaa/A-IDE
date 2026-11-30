#pragma once

#include <cstdint>
#include "TextEditor.h"
#include "ced/ConfigManager.hpp"
#include "ced/ContextGenerator.hpp"

#include <atomic>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace ced {

/**
 * Dear ImGui IDE application integrating ImGuiColorTextEdit, workspace file
 * selection, :gen / Context Generation workflow, prompt/instruction viewer,
 * output viewer, API key config, and error handling.
 */
class IdeApp {
public:
    explicit IdeApp(std::filesystem::path workspaceRoot,
                    std::optional<std::filesystem::path> initialFile = std::nullopt);
    ~IdeApp();

    IdeApp(const IdeApp&) = delete;
    IdeApp& operator=(const IdeApp&) = delete;

    void render();
    bool shouldQuit() const { return shouldQuit_; }

private:
    void renderMenuBar();
    void renderToolbar();
    void renderErrorBanner();
    void renderFileBrowserPane(float width, float height);
    void renderEditorPane(float width, float height);
    void renderOutputPane(float width, float height);
    void renderApiConfigModal();
    void renderSaveAsModal();

    void renderDirectoryTree(const std::filesystem::path& dir);

    bool openFile(const std::filesystem::path& path);
    bool saveCurrentFile();
    bool saveFileAs(const std::filesystem::path& path);
    void newBuffer();

    void configureLanguageForPath(const std::filesystem::path& path);
    void loadPrompts();
    void loadExistingOutputs();

    void executeCommandBar(const std::string& cmd);
    void triggerContextGeneration();
    void pollBackgroundGeneration();

    void pushLog(const std::string& line);
    void setError(const std::string& err);

    std::filesystem::path workspaceRoot_;
    std::filesystem::path currentFile_;
    TextEditor textEditor_;
    bool isDirty_ = false;
    bool darkTheme_ = true;

    ApiConfig apiConfig_;
    std::string instructionsText_;
    std::string barebonesText_;

    std::map<std::string, std::string> outputFiles_;
    std::vector<std::string> logs_;
    std::string lastError_;
    std::string statusText_;

    char openPathBuf_[512]{};
    char commandBuf_[256]{};
    char saveAsBuf_[512]{};
    char apiKeyBuf_[512]{};
    char endpointBuf_[256]{};
    char baseUrlBuf_[512]{};
    bool showApiConfigModal_ = false;
    bool showSaveAsModal_ = false;
    bool revealApiKey_ = false;
    bool shouldQuit_ = false;

    std::atomic<bool> isGenerating_{false};
    std::mutex resultMutex_;
    std::optional<GenerationResult> pendingResult_;
    std::thread workerThread_;
};

} // namespace ced
