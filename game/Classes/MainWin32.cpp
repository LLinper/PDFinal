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
    AppDelegate app(std::wstring_view(args) == L"--scene-smoke");
    const int result = app.run();
    return result == 0 && !app.Completed() ? 2 : result;
}
