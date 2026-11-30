#include "ced/Editor.hpp"
#include "ced/Input.hpp"
#include "ced/PosixTerminal.hpp"
#include "ced/Renderer.hpp"

#include <iostream>
#include <stdexcept>

int main(int argc, char* argv[]) {
    try {
        ced::PosixTerminal terminal;
        ced::Editor editor;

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
