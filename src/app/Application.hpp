#pragma once

#include <string>

namespace pndx::app {

class Application {
public:
    static int runDiagnostics(const std::string& customRoot = "");
    static int runGui(bool smokeUiMode = false, const std::string& customRoot = "");
};

} // namespace pndx::app
