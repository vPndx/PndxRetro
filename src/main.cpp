#include "app/Application.hpp"

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    bool diagnostics = false;
    bool smokeUi = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--version" || arg == "-v") {
            std::cout << "PNDX RETRO " << PNDX_RETRO_VERSION << "\n";
            return 0;
        }
        if (arg == "--diagnostics") {
            diagnostics = true;
        } else if (arg == "--smoke-ui") {
            smokeUi = true;
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: pndx-retro [options]\n"
                      << "  --version       Affiche la version\n"
                      << "  --diagnostics   Audit materiel, chemins et modules sans fenetre\n"
                      << "  --smoke-ui      Demarre SDL2+ImGui, rend 3 frames et quitte\n";
            return 0;
        }
    }

    if (diagnostics) {
        return pndx::app::Application::runDiagnostics();
    }
    return pndx::app::Application::runGui(smokeUi);
}
