// Single-file portable entry point. Qt remains dynamically linked and can be
// replaced in cache/runtime; no administrator install or shell extractor needed.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fdi.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#ifndef MOTION_BRIDGE_PACKAGE_ID
#error MOTION_BRIDGE_PACKAGE_ID must identify the embedded runtime
#endif

namespace {
struct Archive { const unsigned char* data; DWORD size; } archive;
struct Reader { long offset = 0; };
struct Extraction { std::wstring root; bool failed = false; };
bool quiet_errors = false;

void pump_messages() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

LRESULT CALLBACK splash_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        HBRUSH bg = CreateSolidBrush(RGB(32, 32, 32));
        FillRect(dc, &rc, bg);
        DeleteObject(bg);
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(64, 64, 64));
        HGDIOBJ old_pen = SelectObject(dc, pen);
        HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, rc.left, rc.top, rc.right, rc.bottom);
        SelectObject(dc, old_brush);
        SelectObject(dc, old_pen);
        DeleteObject(pen);
        SetBkMode(dc, TRANSPARENT);
        HFONT title_font = CreateFontW(-18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        HFONT sub_font = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        HGDIOBJ old_font = SelectObject(dc, title_font);
        SetTextColor(dc, RGB(243, 243, 243));
        RECT title_rc{rc.left, rc.top + 26, rc.right, rc.top + 56};
        DrawTextW(dc, L"MotionBridge", -1, &title_rc, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        SelectObject(dc, sub_font);
        SetTextColor(dc, RGB(180, 180, 180));
        RECT sub_rc{rc.left, rc.top + 58, rc.right, rc.top + 84};
        DrawTextW(dc, L"Preparing runtime...", -1, &sub_rc, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        SelectObject(dc, old_font);
        DeleteObject(title_font);
        DeleteObject(sub_font);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

HWND create_splash(HINSTANCE instance) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = splash_proc;
    wc.hInstance = instance;
    wc.lpszClassName = L"MotionBridgeLauncherSplash";
    wc.hCursor = LoadCursorW(nullptr, IDC_WAIT);
    RegisterClassExW(&wc);
    constexpr int w = 320, h = 108;
    const int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    const int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"MotionBridge",
        WS_POPUP | WS_VISIBLE, x, y, w, h, nullptr, nullptr, instance, nullptr);
    if (hwnd) {
        ShowWindow(hwnd, SW_SHOWNORMAL);
        SetForegroundWindow(hwnd);
        UpdateWindow(hwnd);
        pump_messages();
    }
    return hwnd;
}

struct ChildWindowSearch { DWORD pid; HWND found; };
BOOL CALLBACK find_child_window(HWND hwnd, LPARAM lp) {
    auto* s = reinterpret_cast<ChildWindowSearch*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != s->pid || !IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER) != nullptr) return TRUE;
    RECT rc{};
    if (!GetWindowRect(hwnd, &rc) || (rc.right - rc.left) < 100 || (rc.bottom - rc.top) < 100) return TRUE;
    s->found = hwnd;
    return FALSE;
}

void* DIAMONDAPI allocate(ULONG size) { return HeapAlloc(GetProcessHeap(), 0, size); }
void DIAMONDAPI release(void* memory) { HeapFree(GetProcessHeap(), 0, memory); }
INT_PTR DIAMONDAPI open_archive(char*, int, int) {
    auto* reader = static_cast<Reader*>(allocate(sizeof(Reader)));
    if (!reader) return -1;
    reader->offset = 0;
    return reinterpret_cast<INT_PTR>(reader);
}
UINT DIAMONDAPI read_archive(INT_PTR handle, void* buffer, UINT count) {
    auto* reader = reinterpret_cast<Reader*>(handle);
    const auto remaining = archive.size - static_cast<DWORD>(reader->offset);
    const auto size = std::min<DWORD>(count, remaining);
    std::memcpy(buffer, archive.data + reader->offset, size);
    reader->offset += size;
    return size;
}
UINT DIAMONDAPI write_file(INT_PTR handle, void* buffer, UINT count) {
    DWORD written = 0;
    return WriteFile(reinterpret_cast<HANDLE>(handle), buffer, count, &written, nullptr) ? written : UINT(-1);
}
int DIAMONDAPI close_archive(INT_PTR handle) { release(reinterpret_cast<void*>(handle)); return 0; }
long DIAMONDAPI seek_archive(INT_PTR handle, long distance, int origin) {
    auto* reader = reinterpret_cast<Reader*>(handle);
    const std::int64_t base = origin == 0 ? 0 : origin == 1 ? reader->offset : origin == 2 ? archive.size : -1;
    const auto offset = base + distance;
    if (base < 0 || offset < 0 || offset > archive.size) return -1;
    reader->offset = static_cast<long>(offset);
    return reader->offset;
}
bool exists(const std::wstring& path) {
    const auto attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}
bool current_marker(const std::wstring& path) {
    const auto file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    wchar_t value[256]{};
    DWORD size = 0;
    const auto ok = ReadFile(file, value, sizeof(value), &size, nullptr);
    CloseHandle(file);
    constexpr wchar_t expected[] = MOTION_BRIDGE_PACKAGE_ID;
    return ok && size == sizeof(expected) && !std::memcmp(value, expected, sizeof(expected));
}
bool clear_runtime(const std::wstring& directory) {
    WIN32_FIND_DATAW info{};
    const auto search = FindFirstFileW((directory + L"\\*").c_str(), &info);
    if (search == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
    bool ok = true;
    do {
        const std::wstring name = info.cFileName;
        if (name == L"." || name == L".." || name == L".extract.lock" || name == L".in-use.lock") continue;
        const auto child = directory + L"\\" + name;
        if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) ok = clear_runtime(child) && ok;
            ok = (RemoveDirectoryW(child.c_str()) != FALSE) && ok;
        } else {
            ok = (DeleteFileW(child.c_str()) != FALSE) && ok;
        }
    } while (FindNextFileW(search, &info));
    FindClose(search);
    return ok;
}
bool directories(const std::wstring& path) {
    if (path.empty()) return false;
    const auto attr = GetFileAttributesW(path.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES) return (attr & FILE_ATTRIBUTE_DIRECTORY) && !(attr & FILE_ATTRIBUTE_REPARSE_POINT);
    const auto split = path.find_last_of(L"\\/");
    if (split != std::wstring::npos && split > 2 && !directories(path.substr(0, split))) return false;
    return CreateDirectoryW(path.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}
std::wstring widen(const char* text) {
    const auto size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0);
    if (size <= 1) return {};
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, result.data(), size);
    result.pop_back();
    return result;
}
INT_PTR DIAMONDAPI extract(FDINOTIFICATIONTYPE type, PFDINOTIFICATION notice) {
    auto& context = *static_cast<Extraction*>(notice->pv);
    if (type == fdintCOPY_FILE) {
        pump_messages();
        auto relative = widen(notice->psz1);
        std::replace(relative.begin(), relative.end(), L'/', L'\\');
        if (relative.empty() || relative.front() == L'\\' || relative.find(L':') != std::wstring::npos) return -1;
        std::size_t start = 0;
        do {
            const auto end = relative.find(L'\\', start);
            const auto segment = relative.substr(start, end - start);
            if (segment.empty() || segment == L".." || segment == L".") return -1;
            if (end == std::wstring::npos) break;
            start = end + 1;
        } while (true);
        const auto path = context.root + L"\\" + relative;
        if (!directories(path.substr(0, path.find_last_of(L'\\')))) return -1;
        const auto old = GetFileAttributesW(path.c_str());
        if (old != INVALID_FILE_ATTRIBUTES && (old & FILE_ATTRIBUTE_REPARSE_POINT)) return -1;
        const auto file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) context.failed = true;
        return file == INVALID_HANDLE_VALUE ? -1 : reinterpret_cast<INT_PTR>(file);
    }
    if (type == fdintCLOSE_FILE_INFO) {
        const auto handle = reinterpret_cast<HANDLE>(notice->hf);
        FILETIME local{}, utc{};
        if (DosDateTimeToFileTime(notice->date, notice->time, &local) && LocalFileTimeToFileTime(&local, &utc))
            SetFileTime(handle, nullptr, nullptr, &utc);
        const auto closed = CloseHandle(handle);
        if (!closed) context.failed = true;
        return closed;
    }
    if (type == fdintNEXT_CABINET) return -1;
    return 0;
}
int error(const wchar_t* message) {
    if (!quiet_errors) MessageBoxW(nullptr, message, L"MotionBridge Portable", MB_OK | MB_ICONERROR);
    return 1;
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR arguments, int show) {
    quiet_errors = std::wstring(arguments) == L"--extract-runtime";
    // Keep this launcher dependent only on Windows system DLLs.
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    std::wstring module(32768, L'\0');
    const auto length = GetModuleFileNameW(nullptr, module.data(), static_cast<DWORD>(module.size()));
    if (!length || length == module.size()) return error(L"Unable to locate the portable application.");
    module.resize(length);
    const auto root = module.substr(0, module.find_last_of(L'\\'));
    const auto runtime = root + L"\\cache\\runtime";
    const auto executable = runtime + L"\\MotionBridge.App.exe";
    if (!directories(runtime) || !directories(root + L"\\config"))
        return error(L"Unable to create portable config/cache folders. Move MotionBridge to a writable folder.");
    const auto lock_path = runtime + L"\\.extract.lock";
    HANDLE lock = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 600; ++attempt) {
        lock = CreateFileW(lock_path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (lock != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_SHARING_VIOLATION) return error(L"Unable to access the portable runtime cache.");
        Sleep(100);
    }
    if (lock == INVALID_HANDLE_VALUE) return error(L"Another MotionBridge instance is still preparing the runtime. Try again shortly.");
    const auto marker = runtime + L"\\.ready";
    const auto usage_path = runtime + L"\\.in-use.lock";
    const bool ready = current_marker(marker) && exists(executable) && exists(runtime + L"\\Qt6Core.dll")
        && exists(runtime + L"\\plugins\\platforms\\qwindows.dll");
    HWND splash = nullptr;
    if (!ready) {
        // Hold Explorer's foreground activation right during cold CAB extraction
        // so we can hand foreground cleanly to MotionBridge.App.exe on first launch.
        if (!quiet_errors && show != SW_HIDE && show != SW_MINIMIZE && show != SW_SHOWMINNOACTIVE) {
            splash = create_splash(instance);
        }
        const auto close_splash = [&] {
            if (splash) { DestroyWindow(splash); splash = nullptr; pump_messages(); }
        };
        const auto exclusive = CreateFileW(usage_path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (exclusive == INVALID_HANDLE_VALUE) { close_splash(); CloseHandle(lock); return error(L"Close the running MotionBridge before updating its portable runtime."); }
        if (!clear_runtime(runtime)) { close_splash(); CloseHandle(exclusive); CloseHandle(lock); return error(L"Unable to refresh the portable runtime cache. Close MotionBridge and retry."); }
        const auto resource = FindResourceW(instance, MAKEINTRESOURCEW(101), RT_RCDATA);
        const auto data = resource ? LoadResource(instance, resource) : nullptr;
        archive = {data ? static_cast<const unsigned char*>(LockResource(data)) : nullptr, resource ? SizeofResource(instance, resource) : 0};
        ERF status{};
        const auto decoder = FDICreate(allocate, release, open_archive, read_archive, write_file, close_archive, seek_archive, cpuUNKNOWN, &status);
        Extraction context{runtime};
        const bool unpacked = archive.data && decoder
            && FDICopy(decoder, const_cast<char*>("runtime.cab"), const_cast<char*>(""), 0, extract, nullptr, &context)
            && !context.failed && exists(executable);
        if (decoder) FDIDestroy(decoder);
        if (!unpacked) { close_splash(); CloseHandle(exclusive); CloseHandle(lock); return error(L"Unable to prepare the embedded runtime. Check free space and write access, then retry."); }
        const auto complete = CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (complete == INVALID_HANDLE_VALUE) { close_splash(); CloseHandle(exclusive); CloseHandle(lock); return error(L"Unable to finalize the portable runtime cache."); }
        constexpr wchar_t identity[] = MOTION_BRIDGE_PACKAGE_ID;
        DWORD written = 0;
        const auto saved = WriteFile(complete, identity, sizeof(identity), &written, nullptr) && written == sizeof(identity);
        CloseHandle(complete);
        CloseHandle(exclusive);
        if (!saved) { DeleteFileW(marker.c_str()); close_splash(); CloseHandle(lock); return error(L"Unable to finalize the portable runtime cache."); }
    }
    const auto usage = CreateFileW(usage_path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    CloseHandle(lock);
    if (usage == INVALID_HANDLE_VALUE) { if (splash) DestroyWindow(splash); return error(L"Unable to access the portable runtime cache."); }
    if (std::wstring(arguments) == L"--extract-runtime") { if (splash) DestroyWindow(splash); CloseHandle(usage); return 0; }
    SetEnvironmentVariableW(L"MOTIONBRIDGE_PORTABLE_ROOT", root.c_str());
    // Parent-shell Qt/MinGW paths must never override the bundled runtime.
    SetEnvironmentVariableW(L"QT_PLUGIN_PATH", (runtime + L"\\plugins").c_str());
    SetEnvironmentVariableW(L"QML_IMPORT_PATH", (runtime + L"\\qml").c_str());
    SetEnvironmentVariableW(L"QML2_IMPORT_PATH", (runtime + L"\\qml").c_str());
    auto command = L"\"" + executable + L"\" " + arguments;
    STARTUPINFOW startup{}; startup.cb = sizeof(startup); startup.wShowWindow = static_cast<WORD>(show); startup.dwFlags = STARTF_USESHOWWINDOW;
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, root.c_str(), &startup, &process)) {
        if (splash) DestroyWindow(splash);
        CloseHandle(usage);
        return error(L"Unable to start MotionBridge from its portable runtime cache.");
    }
    AllowSetForegroundWindow(process.dwProcessId);
    if (splash) {
        // Hand foreground explicitly to the child's main window BEFORE destroying
        // our splash so Windows 11 Desktop Acrylic activates on the first frame.
        const ULONGLONG deadline = GetTickCount64() + 15000;
        HWND child_hwnd = nullptr;
        while (GetTickCount64() < deadline && WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT) {
            pump_messages();
            ChildWindowSearch search{process.dwProcessId, nullptr};
            EnumWindows(find_child_window, reinterpret_cast<LPARAM>(&search));
            if (search.found) { child_hwnd = search.found; break; }
            Sleep(20);
        }
        if (child_hwnd) SetForegroundWindow(child_hwnd);
        DestroyWindow(splash);
        splash = nullptr;
        pump_messages();
    }
    CloseHandle(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD result = 1;
    GetExitCodeProcess(process.hProcess, &result); CloseHandle(process.hProcess);
    CloseHandle(usage);
    return static_cast<int>(result);
}
