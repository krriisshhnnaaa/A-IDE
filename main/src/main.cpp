#include "ced/ConfigManager.hpp"
#include "ced/ContextGenerator.hpp"
#include "ced/Editor.hpp"
#include "ced/GeminiClient.hpp"
#include "ced/Input.hpp"
#include "ced/PosixTerminal.hpp"
#include "ced/Renderer.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {

std::filesystem::path findWorkspaceRoot() {
    std::error_code ec;
    auto cur = std::filesystem::current_path(ec);
    for (int i = 0; i < 6 && !cur.empty(); ++i) {
        if (std::filesystem::exists(cur / "instructions.json", ec) &&
            std::filesystem::exists(cur / "barebones.json", ec)) {
            return cur;
        }
        if (cur == cur.parent_path()) {
            break;
        }
        cur = cur.parent_path();
    }
    return std::filesystem::current_path(ec);
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        ced::PosixTerminal terminal;
        ced::Editor editor;

        const std::filesystem::path workspaceRoot = findWorkspaceRoot();
        editor.setGenHandler([workspaceRoot](const std::string& filePath) -> std::pair<bool, std::string> {
            const ced::ApiConfig cfg = ced::ConfigManager::load(workspaceRoot);
            ced::CurlGeminiTransport transport;
            const auto res = ced::ContextGenerator::generate(
                workspaceRoot, std::filesystem::path(filePath), cfg, transport);
            if (!res.ok) {
                return {false, res.errorMessage};
            }
            return {true, "Generated 4 context artifacts in engg/"};
        });

        if (argc > 1) {
            editor.openFile(argv[1]);
        }

        while (!editor.shouldQuit()) {
            terminal.pollResize();
            const ced::TerminalSize viewSize = terminal.size();
            editor.ensureCursorVisible(viewSize);
            terminal.writeFrame(ced::Renderer::render(editor, viewSize));

            const ced::KeyEvent key = ced::InputDecoder::readKey(terminal);
            terminal.pollResize();
            if (key.code != ced::KeyCode::None) {
                editor.handleKey(key, terminal.size());
            }
        }
    } catch (const std::exception& ex) {
        std::cerr << "ced error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}




