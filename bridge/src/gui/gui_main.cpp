// SPDX-License-Identifier: GPL-3.0-or-later
// DCDU-Bridge.exe: small Windows GUI around the bridge (src/app).
//
//  - three status lamps: GlassOut / Simulator / Display
//  - GlassOut fragment as a dropdown, display found automatically (or chosen / typed)
//  - SimConnect.dll searched at run time, "choose file" as a fallback
//  - "start with Windows" (minimised to the tray)
//
// Settings live in msfs-dcdu.ini: next to the exe if one is there (portable use),
// otherwise in %APPDATA%\XTE-DCDU\. The GUI only changes a few keys in that file and
// keeps everything else (button mapping, comments), so power users can still edit it.
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "app/app.hpp"
#include "core/config.hpp"
#include "core/discovery_reply.hpp"
#include "core/ini_edit.hpp"
#include "gui/default_ini.hpp"
#include "io/discovery.hpp"
#include "io/log.hpp"
#include "io/sim_link_factory.hpp"
#include "io/simconnect_dyn.hpp"

#ifdef _MSC_VER
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace fs = std::filesystem;
using namespace dcdu;

namespace {

// ------------------------------------------------------------------ helpers -------------

bool g_german = false;
const wchar_t* tr(const wchar_t* de, const wchar_t* en) { return g_german ? de : en; }

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0,
                                      nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr,
                        nullptr);
    return s;
}

int64_t steady_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

fs::path exe_path() {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(std::wstring(buf, n));
}

fs::path settings_dir() {
    const fs::path portable = exe_path().parent_path() / L"msfs-dcdu.ini";
    if (fs::exists(portable)) return portable.parent_path();
    PWSTR appdata = nullptr;
    fs::path dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appdata))) {
        dir = fs::path(appdata) / L"XTE-DCDU";
        CoTaskMemFree(appdata);
    } else {
        dir = exe_path().parent_path();
    }
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir;
}

std::string read_file(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

bool write_file(const fs::path& p, const std::string& text) {
    const fs::path tmp = p.wstring() + L".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << text;
        if (!f) return false;
    }
    return MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

// ------------------------------------------------------------------ autostart -----------

constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValue[] = L"XTE-DCDU Bridge";

bool autostart_enabled() {
    wchar_t buf[MAX_PATH * 2];
    DWORD size = sizeof buf;
    return RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ, nullptr, buf,
                        &size) == ERROR_SUCCESS;
}

void set_autostart(bool on) {
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;
    if (on) {
        const std::wstring cmd = L"\"" + exe_path().wstring() + L"\" --minimized";
        RegSetValueExW(key, kRunValue, 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()),
                       static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(key, kRunValue);
    }
    RegCloseKey(key);
}

// ------------------------------------------------------------------ bridge runner -------

// Runs App on a worker thread; restart() applies a new config.
class Runner {
public:
    ~Runner() { stop(); }

    void start(const Config& cfg) {
        stop();
        stop_flag_ = false;
        auto sim = make_sim_link(steady_ms, cfg.simconnect_dll);
        {
            std::lock_guard lock(mu_);
            app_ = std::make_shared<App>(cfg, std::move(sim), steady_ms);
        }
        std::shared_ptr<App> app = app_;
        thread_ = std::thread([this, app] {
            try {
                app->run(stop_flag_);
            } catch (const std::exception& e) {
                log::warn("bridge stopped: %s", e.what());
            }
        });
    }

    void stop() {
        stop_flag_ = true;
        if (thread_.joinable()) thread_.join();
        std::lock_guard lock(mu_);
        app_.reset();
    }

    std::optional<AppStatus> status() {
        std::lock_guard lock(mu_);
        if (!app_) return std::nullopt;
        return app_->status();
    }

private:
    std::mutex mu_;
    std::shared_ptr<App> app_;
    std::thread thread_;
    std::atomic<bool> stop_flag_{false};
};

// ------------------------------------------------------------------ window state --------

enum : int {
    IDC_SOURCE = 101,
    IDC_DISPLAY,
    IDC_SEARCH,
    IDC_DLL,
    IDC_AUTOSTART,
    IDC_LOG,
    IDC_OPENDIR,
    IDC_APPLY_SOURCE,
};
constexpr UINT WM_APP_TRAY = WM_APP + 1;
constexpr UINT WM_APP_FOUND = WM_APP + 2;
constexpr UINT_PTR kTimerId = 1;

enum class Lamp { Red, Yellow, Green, Grey };

struct Ui {
    HWND wnd = nullptr;
    HWND source = nullptr, display = nullptr, search = nullptr, dll = nullptr;
    HWND autostart = nullptr, log = nullptr, opendir = nullptr, apply = nullptr;
    HWND lamp_text[3] = {};
    HFONT font = nullptr, bold = nullptr;
    int dpi = 96;
    Lamp lamps[3] = {Lamp::Grey, Lamp::Grey, Lamp::Grey};
    NOTIFYICONDATAW tray{};
    bool tray_added = false;

    fs::path ini_path;
    Config cfg;
    Runner runner;

    std::mutex log_mu;
    std::deque<std::string> pending_log;
    std::vector<FoundDisplay> found;  // last search result shown in the display box
    std::vector<std::string> last_sources;
    std::atomic<bool> searching{false};
    bool display_edited = false;  // user typed into the display box
} g;

int S(int px) { return MulDiv(px, g.dpi, 96); }

std::wstring get_text(HWND h) {
    const int n = GetWindowTextLengthW(h);
    std::wstring s(static_cast<size_t>(n), L'\0');
    GetWindowTextW(h, s.data(), n + 1);
    return s;
}

// Loads (creating if needed) and parses the INI. On errors: defaults + log message.
Config load_config() {
    if (!fs::exists(g.ini_path)) write_file(g.ini_path, kDefaultIni);
    const std::string text = read_file(g.ini_path);
    auto parsed = parse_config(text);
    if (auto* c = std::get_if<Config>(&parsed)) return *c;
    for (const auto& e : std::get<std::vector<ConfigError>>(parsed))
        log::warn("%s line %d: %s", narrow(g.ini_path.wstring()).c_str(), e.line, e.message.c_str());
    log::warn("using the built-in defaults instead");
    return std::get<Config>(parse_config(kDefaultIni));
}

void save_setting(const char* section, const char* key, const std::string& value) {
    std::string text = fs::exists(g.ini_path) ? read_file(g.ini_path) : std::string(kDefaultIni);
    text = ini_set(text, section, key, value);
    if (!write_file(g.ini_path, text))
        log::warn("cannot write %s", narrow(g.ini_path.wstring()).c_str());
}

void restart_bridge() {
    g.cfg = load_config();
    g.runner.start(g.cfg);
}

// ------------------------------------------------------------------ display box ---------

std::wstring display_label(const FoundDisplay& d) {
    std::wstring s = widen(d.name.empty() ? "xte-dcdu" : d.name) + L"  " + widen(d.ip);
    if (!d.id.empty()) s += L"  (id " + widen(d.id) + L")";
    if (d.busy) s += tr(L"  - belegt", L"  - busy");
    return s;
}

void fill_display_box() {
    SendMessageW(g.display, CB_RESETCONTENT, 0, 0);
    SendMessageW(g.display, CB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(tr(L"Automatisch finden (empfohlen)", L"Find automatically (recommended)")));
    for (const auto& d : g.found)
        SendMessageW(g.display, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(display_label(d).c_str()));

    int sel = -1;
    if (is_auto_host(g.cfg.esp_host)) {
        sel = 0;
        for (size_t i = 0; i < g.found.size(); ++i)
            if (!g.cfg.esp_id.empty() && g.found[i].id == g.cfg.esp_id) sel = static_cast<int>(i) + 1;
    }
    if (sel >= 0) SendMessageW(g.display, CB_SETCURSEL, sel, 0);
    else SetWindowTextW(g.display, widen(g.cfg.esp_host).c_str());  // manual IP / name
}

void start_search() {
    if (g.searching.exchange(true)) return;
    EnableWindow(g.search, FALSE);
    SetWindowTextW(g.search, tr(L"Suche ...", L"Searching ..."));
    HWND wnd = g.wnd;
    std::thread([wnd] {
        auto* found = new std::vector<FoundDisplay>(discover_displays(1200, true));
        PostMessageW(wnd, WM_APP_FOUND, 0, reinterpret_cast<LPARAM>(found));
    }).detach();
}

void save_display(const std::string& host, const std::string& id) {
    if (host == g.cfg.esp_host && id == g.cfg.esp_id) return;
    save_setting("esp", "host", host);
    save_setting("esp", "id", id);
    log::info("display setting: %s%s%s", host.c_str(), id.empty() ? "" : ", id ", id.c_str());
    restart_bridge();
}

// The user picked an entry of the display box (0 = automatic).
void apply_display_index(int sel) {
    if (sel == 0) {
        save_display("auto", "");
    } else if (sel > 0 && static_cast<size_t>(sel - 1) < g.found.size()) {
        const auto& d = g.found[static_cast<size_t>(sel - 1)];
        // With an id keep "auto", so the display is found again after its IP changes.
        if (!d.id.empty()) save_display("auto", d.id);
        else save_display(d.ip, "");
    }
}

// The user typed into the display box: an entry's text, an IP address or a host name.
void apply_display_text() {
    std::wstring text = get_text(g.display);
    const int idx = static_cast<int>(
        SendMessageW(g.display, CB_FINDSTRINGEXACT, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(text.c_str())));
    if (idx != CB_ERR) return apply_display_index(idx);
    std::string typed = narrow(text);
    while (!typed.empty() && typed.back() == ' ') typed.pop_back();
    while (!typed.empty() && typed.front() == ' ') typed.erase(0, 1);
    if (typed.empty()) return;
    save_display(typed, "");
}

// ------------------------------------------------------------------ source box ----------

void apply_source(const std::wstring& name) {
    std::string v = narrow(name);
    while (!v.empty() && v.back() == ' ') v.pop_back();
    if (v.empty() || v == g.cfg.panel) return;
    save_setting("glassout", "panel", v);
    log::info("source changed to '%s'", v.c_str());
    restart_bridge();
}

void refresh_source_list(const AppStatus& st) {
    std::vector<std::string> list = st.fragments;
    for (const auto& p : st.panels) list.push_back(p);
    if (list == g.last_sources) return;
    g.last_sources = list;
    // Do not disturb the user while the list is open or being typed in.
    if (SendMessageW(g.source, CB_GETDROPPEDSTATE, 0, 0)) return;
    const std::wstring current = widen(g.cfg.panel);
    SendMessageW(g.source, CB_RESETCONTENT, 0, 0);
    for (const auto& s : list)
        SendMessageW(g.source, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(widen(s).c_str()));
    SetWindowTextW(g.source, current.c_str());
}

// ------------------------------------------------------------------ SimConnect ----------

void choose_dll() {
    wchar_t file[MAX_PATH] = L"SimConnect.dll";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = g.wnd;
    ofn.lpstrFilter = L"SimConnect.dll\0SimConnect.dll\0DLL\0*.dll\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = tr(L"SimConnect.dll auswählen", L"Choose SimConnect.dll");
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return;
    if (!simconnect::is_usable_dll(file)) {
        MessageBoxW(g.wnd,
                    tr(L"Diese Datei ist keine passende 64-Bit-SimConnect.dll.",
                       L"This file is not a usable 64-bit SimConnect.dll."),
                    L"XTE-DCDU Bridge", MB_ICONWARNING);
        return;
    }
    save_setting("sim", "simconnect_dll", narrow(file));
    restart_bridge();
}

// ------------------------------------------------------------------ status --------------

void set_lamp(int i, Lamp l, const std::wstring& text) {
    if (g.lamps[i] != l) {
        g.lamps[i] = l;
        RECT r{S(16), S(52 + i * 30), S(34), S(70 + i * 30)};
        InvalidateRect(g.wnd, &r, TRUE);
    }
    if (get_text(g.lamp_text[i]) != text) SetWindowTextW(g.lamp_text[i], text.c_str());
}

void update_status() {
    const auto st_opt = g.runner.status();
    if (!st_opt) return;
    const AppStatus& st = *st_opt;

    // GlassOut
    if (!st.glassout_connected) {
        set_lamp(0, Lamp::Red, tr(L"GlassOut: nicht erreichbar - läuft GlassOut?",
                                  L"GlassOut: not reachable - is GlassOut running?"));
    } else if (st.receiving) {
        set_lamp(0, Lamp::Green, std::wstring(tr(L"GlassOut: empfange \x201E", L"GlassOut: receiving \"")) +
                                     widen(st.showing) + tr(L"\x201C", L"\""));
    } else if (!st.showing.empty()) {
        set_lamp(0, Lamp::Yellow, std::wstring(tr(L"GlassOut: \x201E", L"GlassOut: \"")) + widen(st.showing) +
                                      tr(L"\x201C abonniert, noch kein Bild", L"\" subscribed, no picture yet"));
    } else {
        std::wstring t = tr(L"GlassOut verbunden - Quelle unten wählen", L"GlassOut connected - choose the source below");
        if (st.msfs_state != "connected" && !st.msfs_state.empty())
            t = std::wstring(tr(L"GlassOut verbunden, MSFS: ", L"GlassOut connected, MSFS: ")) + widen(st.msfs_state);
        set_lamp(0, Lamp::Yellow, t);
    }

    // Simulator
    const bool dll = simconnect_available(g.cfg.simconnect_dll);
    ShowWindow(g.dll, dll ? SW_HIDE : SW_SHOW);
    if (!dll)
        set_lamp(1, Lamp::Red, tr(L"SimConnect.dll nicht gefunden - Bild geht, Tasten nicht",
                                  L"SimConnect.dll not found - picture works, buttons don't"));
    else if (st.sim_connected)
        set_lamp(1, Lamp::Green, std::wstring(tr(L"Simulator verbunden", L"Simulator connected")) +
                                     (st.aircraft.empty() ? L"" : L" - " + widen(st.aircraft)));
    else
        set_lamp(1, Lamp::Yellow, tr(L"Simulator: wartet auf MSFS", L"Simulator: waiting for MSFS"));

    // Display
    if (st.display_connected)
        set_lamp(2, Lamp::Green, std::wstring(tr(L"Display verbunden: ", L"Display connected: ")) + widen(st.display_host));
    else if (!st.display_host.empty())
        set_lamp(2, Lamp::Yellow, std::wstring(tr(L"Display ", L"Display ")) + widen(st.display_host) +
                                      tr(L" gefunden - wartet auf DCDU-Bild", L" found - waiting for the DCDU picture"));
    else
        set_lamp(2, Lamp::Red, tr(L"Display: suche ... (eingeschaltet? gleiches Netz?)",
                                  L"Display: searching ... (powered? same network?)"));

    refresh_source_list(st);
}

void flush_log() {
    std::deque<std::string> lines;
    {
        std::lock_guard lock(g.log_mu);
        lines.swap(g.pending_log);
    }
    if (lines.empty()) return;
    std::wstring add;
    for (auto& l : lines) {
        for (char& c : l)
            if (c == '\n') c = ' ';
        add += widen(l) + L"\r\n";
    }
    // Keep the box at a sane size: drop the oldest half when it gets long.
    if (GetWindowTextLengthW(g.log) > 60000) {
        std::wstring all = get_text(g.log);
        all.erase(0, all.size() / 2);
        const size_t nl = all.find(L"\r\n");
        if (nl != std::wstring::npos) all.erase(0, nl + 2);
        SetWindowTextW(g.log, all.c_str());
    }
    const int end = GetWindowTextLengthW(g.log);
    SendMessageW(g.log, EM_SETSEL, end, end);
    SendMessageW(g.log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(add.c_str()));
}

// ------------------------------------------------------------------ tray ----------------

void tray_add() {
    if (g.tray_added) return;
    g.tray.cbSize = sizeof g.tray;
    g.tray.hWnd = g.wnd;
    g.tray.uID = 1;
    g.tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g.tray.uCallbackMessage = WM_APP_TRAY;
    g.tray.hIcon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1),
                                                 IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                                 GetSystemMetrics(SM_CYSMICON), 0));
    if (!g.tray.hIcon) g.tray.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(g.tray.szTip, L"XTE-DCDU Bridge");
    g.tray_added = Shell_NotifyIconW(NIM_ADD, &g.tray) != FALSE;
}

void tray_remove() {
    if (g.tray_added) Shell_NotifyIconW(NIM_DELETE, &g.tray);
    g.tray_added = false;
}

void show_window() {
    ShowWindow(g.wnd, SW_SHOW);
    ShowWindow(g.wnd, SW_RESTORE);
    SetForegroundWindow(g.wnd);
}

// ------------------------------------------------------------------ layout --------------

HWND make(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id,
          DWORD ex = 0) {
    HWND c = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h),
                             g.wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
    return c;
}

void create_fonts() {
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    LOGFONTW lf = ncm.lfMessageFont;
    lf.lfHeight = -MulDiv(10, g.dpi, 72);
    g.font = CreateFontIndirectW(&lf);
    lf.lfWeight = FW_BOLD;
    lf.lfHeight = -MulDiv(12, g.dpi, 72);
    g.bold = CreateFontIndirectW(&lf);
}

void build_ui() {
    create_fonts();
    HWND title = make(L"STATIC", (std::wstring(L"XTE-DCDU Bridge  ") + widen(MSFS_DCDU_VERSION)).c_str(),
                      0, 16, 12, 400, 26, 0);
    SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(g.bold), TRUE);

    for (int i = 0; i < 3; ++i)
        g.lamp_text[i] = make(L"STATIC", L"", SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS, 42, 52 + i * 30, 420, 20, 0);
    g.dll = make(L"BUTTON", tr(L"Datei wählen ...", L"Choose file ..."), BS_PUSHBUTTON, 470, 79, 120, 24, IDC_DLL);

    make(L"STATIC", tr(L"Quelle (GlassOut-Fragment):", L"Source (GlassOut fragment):"), 0, 16, 150, 300, 20, 0);
    g.source = make(WC_COMBOBOXW, L"", CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL | WS_TABSTOP,
                    16, 172, 444, 300, IDC_SOURCE);
    g.apply = make(L"BUTTON", tr(L"Übernehmen", L"Apply"), BS_PUSHBUTTON | WS_TABSTOP, 470, 171, 120, 26,
                   IDC_APPLY_SOURCE);

    make(L"STATIC", L"Display:", 0, 16, 210, 300, 20, 0);
    g.display = make(WC_COMBOBOXW, L"", CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL | WS_TABSTOP,
                     16, 232, 444, 300, IDC_DISPLAY);
    g.search = make(L"BUTTON", tr(L"Suchen", L"Search"), BS_PUSHBUTTON | WS_TABSTOP, 470, 231, 120, 26,
                    IDC_SEARCH);

    g.autostart = make(L"BUTTON", tr(L"Mit Windows starten (im Infobereich)", L"Start with Windows (in the tray)"),
                       BS_AUTOCHECKBOX | WS_TABSTOP, 16, 272, 360, 22, IDC_AUTOSTART);
    SendMessageW(g.autostart, BM_SETCHECK, autostart_enabled() ? BST_CHECKED : BST_UNCHECKED, 0);
    g.opendir = make(L"BUTTON", tr(L"Einstellungsordner", L"Settings folder"), BS_PUSHBUTTON, 410, 270, 180, 26,
                     IDC_OPENDIR);

    g.log = make(L"EDIT", L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_HSCROLL,
                 16, 306, 574, 210, IDC_LOG, WS_EX_CLIENTEDGE);
    SendMessageW(g.log, EM_SETLIMITTEXT, 0, 0);

    fill_display_box();
    SetWindowTextW(g.source, widen(g.cfg.panel).c_str());
}

void paint_lamps(HDC dc) {
    for (int i = 0; i < 3; ++i) {
        COLORREF c = RGB(150, 150, 150);
        if (g.lamps[i] == Lamp::Red) c = RGB(220, 60, 50);
        if (g.lamps[i] == Lamp::Yellow) c = RGB(235, 170, 30);
        if (g.lamps[i] == Lamp::Green) c = RGB(40, 180, 90);
        HBRUSH b = CreateSolidBrush(c);
        HGDIOBJ ob = SelectObject(dc, b);
        HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
        Ellipse(dc, S(18), S(54 + i * 30), S(33), S(69 + i * 30));
        SelectObject(dc, op);
        SelectObject(dc, ob);
        DeleteObject(b);
    }
}

// ------------------------------------------------------------------ window proc ---------

LRESULT CALLBACK wnd_proc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        g.wnd = wnd;
        build_ui();
        SetTimer(wnd, kTimerId, 500, nullptr);
        start_search();
        return 0;
    case WM_TIMER:
        flush_log();
        update_status();
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(wnd, &ps);
        paint_lamps(dc);
        EndPaint(wnd, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
        if (reinterpret_cast<HWND>(lp) != g.log) {
            SetBkMode(reinterpret_cast<HDC>(wp), TRANSPARENT);
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
        }
        break;
    case WM_COMMAND: {
        const int id = LOWORD(wp), code = HIWORD(wp);
        if (id == IDC_SEARCH && code == BN_CLICKED) start_search();
        else if (id == IDC_DLL && code == BN_CLICKED) choose_dll();
        else if (id == IDC_AUTOSTART && code == BN_CLICKED)
            set_autostart(SendMessageW(g.autostart, BM_GETCHECK, 0, 0) == BST_CHECKED);
        else if (id == IDC_OPENDIR && code == BN_CLICKED)
            ShellExecuteW(wnd, L"open", g.ini_path.parent_path().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        else if (id == IDC_SOURCE && code == CBN_SELENDOK) {
            const int sel = static_cast<int>(SendMessageW(g.source, CB_GETCURSEL, 0, 0));
            if (sel >= 0) {
                wchar_t buf[512];
                SendMessageW(g.source, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(buf));
                apply_source(buf);
            }
        } else if (id == IDC_APPLY_SOURCE && code == BN_CLICKED) {
            apply_source(get_text(g.source));
        } else if (id == IDC_DISPLAY && code == CBN_SELENDOK) {
            g.display_edited = false;
            apply_display_index(static_cast<int>(SendMessageW(g.display, CB_GETCURSEL, 0, 0)));
        } else if (id == IDC_DISPLAY && code == CBN_EDITCHANGE) {
            g.display_edited = true;
        } else if (id == IDC_DISPLAY && code == CBN_KILLFOCUS && g.display_edited) {
            g.display_edited = false;
            apply_display_text();
        } else if (id == IDOK) {  // Enter key (IsDialogMessage)
            HWND f = GetFocus();
            if (f && GetParent(f) == g.source) apply_source(get_text(g.source));
            if (f && GetParent(f) == g.display && g.display_edited) {
                g.display_edited = false;
                apply_display_text();
            }
        }
        return 0;
    }
    case WM_APP_FOUND: {
        std::unique_ptr<std::vector<FoundDisplay>> found(reinterpret_cast<std::vector<FoundDisplay>*>(lp));
        g.found = *found;
        g.searching = false;
        EnableWindow(g.search, TRUE);
        SetWindowTextW(g.search, tr(L"Suchen", L"Search"));
        if (!SendMessageW(g.display, CB_GETDROPPEDSTATE, 0, 0) && GetFocus() != g.display)
            fill_display_box();
        log::info("display search: %zu found", g.found.size());
        return 0;
    }
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) {
            tray_add();
            ShowWindow(wnd, SW_HIDE);
        }
        return 0;
    case WM_APP_TRAY:
        if (LOWORD(lp) == WM_LBUTTONUP || LOWORD(lp) == WM_LBUTTONDBLCLK) {
            show_window();
        } else if (LOWORD(lp) == WM_RBUTTONUP) {
            HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING, 1, tr(L"Öffnen", L"Open"));
            AppendMenuW(m, MF_STRING, 2, tr(L"Beenden", L"Exit"));
            POINT pt;
            GetCursorPos(&pt);
            SetForegroundWindow(wnd);
            const int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, wnd, nullptr);
            DestroyMenu(m);
            if (cmd == 1) show_window();
            if (cmd == 2) DestroyWindow(wnd);
        }
        return 0;
    case WM_DESTROY:
        KillTimer(wnd, kTimerId);
        tray_remove();
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(wnd, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmdline, int show) {
    // One instance only: a second start brings the first one to the front.
    HANDLE single = CreateMutexW(nullptr, TRUE, L"XTE-DCDU-Bridge-single");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND other = FindWindowW(L"XteDcduBridge", nullptr)) {
            ShowWindow(other, SW_SHOW);
            ShowWindow(other, SW_RESTORE);
            SetForegroundWindow(other);
        }
        return 0;
    }

    g_german = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_GERMAN;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof icc;
    icc.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    const bool minimized = cmdline && wcsstr(cmdline, L"--minimized");

    g.ini_path = settings_dir() / L"msfs-dcdu.ini";
    const fs::path log_path = g.ini_path.parent_path() / L"bridge.log";
    { std::ofstream truncate(log_path, std::ios::trunc); }
    g.cfg = load_config();
    log::init(g.cfg.log_level, narrow(log_path.wstring()));
    log::set_sink([](const std::string& line) {
        std::lock_guard lock(g.log_mu);
        g.pending_log.push_back(line);
        if (g.pending_log.size() > 2000) g.pending_log.pop_front();
    });
    log::info("XTE-DCDU Bridge %s - settings: %s", MSFS_DCDU_VERSION, narrow(g.ini_path.wstring()).c_str());

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    wc.lpszClassName = L"XteDcduBridge";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);

    g.dpi = static_cast<int>(GetDpiForSystem());
    RECT r{0, 0, S(606), S(532)};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectExForDpi(&r, style, FALSE, 0, static_cast<UINT>(g.dpi));
    HWND wnd = CreateWindowExW(0, wc.lpszClassName, L"XTE-DCDU Bridge", style, CW_USEDEFAULT,
                               CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr,
                               inst, nullptr);
    if (!wnd) return 1;

    g.runner.start(g.cfg);

    if (minimized) {
        tray_add();
    } else {
        ShowWindow(wnd, show);
        UpdateWindow(wnd);
    }

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(wnd, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    g.runner.stop();
    log::set_sink(nullptr);
    ReleaseMutex(single);
    return 0;
}
