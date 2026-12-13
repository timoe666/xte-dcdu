// SPDX-License-Identifier: GPL-3.0-or-later
// SimConnect, loaded at run time with LoadLibrary instead of linked at build time.
//
// The bridge therefore builds without the MSFS SDK and ships without SimConnect.dll.
// At start it looks for a SimConnect.dll the user already has (MSFS SDK, next to the
// exe, a path chosen in the GUI). Only the few calls the bridge uses are declared here,
// with the documented SimConnect ABI (all values are plain 32-bit DWORDs).
#pragma once

#include <windows.h>

#include <filesystem>
#include <string>
#include <vector>

namespace dcdu::simconnect {

using DWORD_ID = DWORD;

constexpr DWORD kRecvIdException = 1;
constexpr DWORD kRecvIdOpen = 2;
constexpr DWORD kRecvIdQuit = 3;
constexpr DWORD kDataTypeFloat64 = 4;
constexpr DWORD kObjectIdUser = 0;
constexpr DWORD kUnused = 0xFFFFFFFFu;

#pragma pack(push, 1)
struct Recv {
    DWORD size;
    DWORD version;
    DWORD id;
};
struct RecvException : Recv {
    DWORD exception;
    DWORD send_id;
    DWORD index;
};
#pragma pack(pop)

using OpenFn = HRESULT(__stdcall*)(HANDLE* handle, LPCSTR name, HWND wnd, DWORD user_event,
                                   HANDLE event, DWORD config_index);
using CloseFn = HRESULT(__stdcall*)(HANDLE handle);
using GetNextDispatchFn = HRESULT(__stdcall*)(HANDLE handle, Recv** data, DWORD* size);
using AddToDataDefinitionFn = HRESULT(__stdcall*)(HANDLE handle, DWORD_ID define_id,
                                                  const char* datum, const char* units,
                                                  DWORD datum_type, float epsilon,
                                                  DWORD datum_id);
using SetDataOnSimObjectFn = HRESULT(__stdcall*)(HANDLE handle, DWORD_ID define_id,
                                                 DWORD object_id, DWORD flags,
                                                 DWORD array_count, DWORD unit_size,
                                                 void* data);

struct Api {
    HMODULE module = nullptr;
    std::filesystem::path path;  // where the DLL was loaded from
    OpenFn Open = nullptr;
    CloseFn Close = nullptr;
    GetNextDispatchFn GetNextDispatch = nullptr;
    AddToDataDefinitionFn AddToDataDefinition = nullptr;
    SetDataOnSimObjectFn SetDataOnSimObject = nullptr;

    bool loaded() const { return module != nullptr; }
};

// Places where a SimConnect.dll is looked for, most specific first:
// |preferred| (GUI/INI setting, may be empty), next to the exe, MSFS2024_SDK / MSFS_SDK
// environment variables, "<drive>:\MSFS 2024 SDK" and "<drive>:\MSFS SDK" on every fixed
// drive. Only existing files are returned.
std::vector<std::filesystem::path> candidate_paths(const std::filesystem::path& preferred);

// Loads the first candidate that is a usable SimConnect.dll (all functions present).
// Process-wide; later calls return the same Api. Thread-safe.
const Api& load(const std::filesystem::path& preferred);

// UTF-8 string <-> path, independent of the Windows ANSI code page.
std::filesystem::path utf8_path(const std::string& utf8);
std::string path_utf8(const std::filesystem::path& p);

// Checks a single file without keeping it loaded (for the GUI's "choose file" button).
bool is_usable_dll(const std::filesystem::path& file);

}  // namespace dcdu::simconnect
