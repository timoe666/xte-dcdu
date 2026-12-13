// SPDX-License-Identifier: GPL-3.0-or-later
#include "io/simconnect_dyn.hpp"

#include <cstdlib>
#include <mutex>

#include "io/log.hpp"

namespace dcdu::simconnect {
namespace fs = std::filesystem;

namespace {

fs::path exe_dir() {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(std::wstring(buf, n)).parent_path();
}

fs::path env_path(const wchar_t* name) {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(name, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return {};
    return fs::path(std::wstring(buf, n));
}

bool exists_file(const fs::path& p) {
    std::error_code ec;
    return !p.empty() && fs::is_regular_file(p, ec);
}

template <typename T>
bool resolve(HMODULE m, const char* name, T& out) {
    out = reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(m, name)));
    return out != nullptr;
}

bool fill(Api& api, HMODULE m) {
    return resolve(m, "SimConnect_Open", api.Open) && resolve(m, "SimConnect_Close", api.Close) &&
           resolve(m, "SimConnect_GetNextDispatch", api.GetNextDispatch) &&
           resolve(m, "SimConnect_AddToDataDefinition", api.AddToDataDefinition) &&
           resolve(m, "SimConnect_SetDataOnSimObject", api.SetDataOnSimObject);
}

// LOAD_WITH_ALTERED_SEARCH_PATH: dependencies of the DLL are looked up next to it.
HMODULE load_module(const fs::path& p) {
    return LoadLibraryExW(p.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
}

}  // namespace

fs::path utf8_path(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return fs::path(w);
}

std::string path_utf8(const fs::path& p) {
    const std::wstring& w = p.native();
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0,
                                      nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr,
                        nullptr);
    return s;
}

std::vector<fs::path> candidate_paths(const fs::path& preferred) {
    std::vector<fs::path> raw;
    if (!preferred.empty()) raw.push_back(preferred);
    raw.push_back(exe_dir() / L"SimConnect.dll");
    for (const wchar_t* var : {L"MSFS2024_SDK", L"MSFS_SDK"}) {
        const fs::path sdk = env_path(var);
        if (!sdk.empty()) raw.push_back(sdk / L"SimConnect SDK" / L"lib" / L"SimConnect.dll");
    }
    const DWORD drives = GetLogicalDrives();
    for (int i = 0; i < 26; ++i) {
        if (!(drives & (1u << i))) continue;
        const std::wstring root = std::wstring(1, static_cast<wchar_t>(L'A' + i)) + L":\\";
        if (GetDriveTypeW(root.c_str()) != DRIVE_FIXED) continue;
        for (const wchar_t* dir : {L"MSFS 2024 SDK", L"MSFS SDK"})
            raw.push_back(fs::path(root) / dir / L"SimConnect SDK" / L"lib" / L"SimConnect.dll");
    }
    std::vector<fs::path> out;
    for (const auto& p : raw)
        if (exists_file(p)) out.push_back(p);
    return out;
}

bool is_usable_dll(const fs::path& file) {
    if (!exists_file(file)) return false;
    HMODULE m = load_module(file);
    if (!m) return false;
    Api probe;
    const bool ok = fill(probe, m);
    FreeLibrary(m);
    return ok;
}

const Api& load(const fs::path& preferred) {
    static std::mutex mu;
    static Api api;
    static bool tried = false;
    static fs::path tried_preferred;
    std::lock_guard lock(mu);
    // Once loaded it stays loaded. A failed search is repeated only for a new setting.
    if (api.loaded() || (tried && preferred == tried_preferred)) return api;
    tried = true;
    tried_preferred = preferred;

    for (const fs::path& p : candidate_paths(preferred)) {
        HMODULE m = load_module(p);
        if (!m) {
            log::verbose("SimConnect: cannot load %s (error %lu)", path_utf8(p).c_str(),
                         GetLastError());
            continue;
        }
        Api a;
        if (!fill(a, m)) {
            log::verbose("SimConnect: %s is not a usable SimConnect.dll", path_utf8(p).c_str());
            FreeLibrary(m);
            continue;
        }
        a.module = m;
        a.path = p;
        api = a;
        log::info("SimConnect: using %s", path_utf8(p).c_str());
        return api;
    }
    // Last resort: the normal DLL search order (PATH etc.).
    if (HMODULE m = LoadLibraryW(L"SimConnect.dll")) {
        Api a;
        if (fill(a, m)) {
            wchar_t buf[MAX_PATH];
            const DWORD n = GetModuleFileNameW(m, buf, MAX_PATH);
            a.module = m;
            a.path = fs::path(std::wstring(buf, n));
            api = a;
            log::info("SimConnect: using %s", path_utf8(api.path).c_str());
            return api;
        }
        FreeLibrary(m);
    }
    log::warn("SimConnect.dll not found: the DCDU picture works, the buttons do not. Install "
              "the free MSFS SDK (SimConnect) or choose a SimConnect.dll in the settings.");
    return api;
}

}  // namespace dcdu::simconnect
