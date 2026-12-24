#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>
#include <vector>

static std::wstring AppDirectory() {
    std::vector<wchar_t> buffer(32768);
    DWORD n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (n == 0 || n >= buffer.size()) return L".";
    std::wstring path(buffer.data(), n);
    const auto slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : path.substr(0, slash);
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SYSTEM_INFO info{};
    GetNativeSystemInfo(&info);
    const bool is64 = info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 ||
                      info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64 ||
                      info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_IA64;

    const std::wstring base = AppDirectory();
    const std::wstring exe = base + (is64 ? L"\\x64\\FLIXORA-PC.exe" : L"\\x86\\FLIXORA-PC.exe");
    DWORD attrs = GetFileAttributesW(exe.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        MessageBoxW(nullptr, L"The FLIXORA application files are missing. Please extract the complete package and try again.",
                    L"FLIXORA", MB_OK | MB_ICONERROR);
        return 1;
    }

    std::wstring command = L"\"" + exe + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                        base.c_str(), &si, &pi)) {
        MessageBoxW(nullptr, L"FLIXORA could not be started. Please try extracting the package again.",
                    L"FLIXORA", MB_OK | MB_ICONERROR);
        return 2;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
