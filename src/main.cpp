#include "nexcomp/core/cli.hpp"

#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>

int wmain(int argc, wchar_t** argv) {
    // Keep the Windows command line in UTF-16 until it is explicitly
    // converted to UTF-8. A narrow main(char**) uses the active ANSI code
    // page and can replace Cyrillic and other characters with '?'.
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    std::vector<std::string> utf8_storage;
    utf8_storage.reserve(static_cast<std::size_t>(argc));

    for (int i = 0; i < argc; ++i) {
        const int required = WideCharToMultiByte(
            CP_UTF8, WC_ERR_INVALID_CHARS, argv[i], -1,
            nullptr, 0, nullptr, nullptr);
        if (required <= 0) {
            return 2;
        }

        std::string converted(static_cast<std::size_t>(required), '\0');
        const int written = WideCharToMultiByte(
            CP_UTF8, WC_ERR_INVALID_CHARS, argv[i], -1,
            converted.data(), required, nullptr, nullptr);
        if (written != required) {
            return 2;
        }

        converted.pop_back(); // Remove the terminating NUL.
        utf8_storage.push_back(std::move(converted));
    }

    std::vector<char*> utf8_argv;
    utf8_argv.reserve(utf8_storage.size());
    for (auto& argument : utf8_storage) {
        utf8_argv.push_back(argument.data());
    }

    return nexcomp::run_cli(argc, utf8_argv.data());
}
#else
int main(int argc, char** argv) {
    return nexcomp::run_cli(argc, argv);
}
#endif
