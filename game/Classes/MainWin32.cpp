#include <windows.h>

#include <filesystem>
#include <string>
#include <string_view>

#include "AppDelegate.h"

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int) {
    std::wstring executable(32768, L'\0');
    const auto length = GetModuleFileNameW(nullptr, executable.data(),
                                           static_cast<DWORD>(executable.size()));
    if (length == 0 || length >= executable.size()) {
        return 1;
    }
    executable.resize(length);
    std::error_code error;
    std::filesystem::current_path(std::filesystem::path(executable).parent_path(), error);
    if (error) {
        return 1;
    }
    std::wstring_view options(args);
    constexpr auto whitespace = L" \t\r\n\v\f";
    const auto first = options.find_first_not_of(whitespace);
    if (first == std::wstring_view::npos) {
        options = {};
    } else {
        options = options.substr(first, options.find_last_not_of(whitespace) - first + 1);
    }
    constexpr std::wstring_view smoke = L"--scene-smoke";
    if (options.find(smoke) != std::wstring_view::npos && options != smoke) {
        return 2;  // A malformed test invocation must not open an interactive window.
    }
    AppDelegate app(options == smoke);
    const int result = app.run();
    return result == 0 && !app.Completed() ? 2 : result;
}
