#define WINVER 0x0a00
#define _WIN32_WINNT 0x0a00
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellscalingapi.h>
#include <mmsystem.h>
#include <gdiplus.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <stdio.h>
#include <initializer_list>
#include <wchar.h>
#include "motion.h"
using namespace Gdiplus;
constexpr wchar_t CLASS_NAME[] = L"PurrsorWindowsSettings";
constexpr UINT TRAY = WM_APP + 20, STOP = WM_APP + 21;
constexpr int W = 510, H = 568;
enum Cmd {
    Language = 101,
    Coat,
    CatSize,
    Chase,
    Sounds,
    Naps,
    Startup,
    Dot,
    Pause,
    Quit,
    Settings,
    TestSwat,
    TestPurr,
    TestRoll,
    TestMeow,
    TestSpin,
    Hide,
    AppearanceButton,
    YarnButton,
    RecallYarn,
    HideWhileTyping
};
static HINSTANCE inst;
static HWND panel, layer;
static UINT dpi = 96, taskbarMessage = 0;
static HFONT bodyFont, boldFont, titleFont;
static HBRUSH paper, white;
static bool paused = false, zh = false, hotkey = false, testing = false;
static int language = 0, coat = 0, sizeChoice = 1, chase = 1;
static bool sound = true, naps = true, dot = false;
static wchar_t ini[MAX_PATH], exe[MAX_PATH], shortcut[MAX_PATH];
static PetState cat;
static PetVisibility presence;
static bool hideWhileTyping = true, keyboardActive = false;
static BYTE previousAlpha = 255;
static const BYTE* atlas = nullptr;
static DWORD atlasBytes = 0;
static const Frame* frames;
#include "appearance.h"
static double lastTick = 0, lastPaint = 0;
static int previousFrame = -1, previousX = 0, previousY = 0;
static double previousScale = 0;
static bool visible = false;
static int wheel = 0;
static unsigned presses = 0, lastButtons = 0;
static UINT interval = 0;
static NOTIFYICONDATAW tray = {};
static int px(int logical) {
    return MulDiv(logical, dpi, 96);
}
static const wchar_t* tr(const wchar_t* cn, const wchar_t* en) {
    return zh ? cn : en;
}
static double seconds() {
    LARGE_INTEGER n, f;
    QueryPerformanceCounter(&n);
    QueryPerformanceFrequency(&f);
    return (double)n.QuadPart / f.QuadPart;
}
static const BYTE* resource(WORD id, DWORD* length = nullptr) {
    auto r = FindResourceW(inst, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!r)
        return nullptr;
    if (length)
        *length = SizeofResource(inst, r);
    return (const BYTE*)LockResource(LoadResource(inst, r));
}
static bool loadAtlas() {
    atlas = resource(101, &atlasBytes);
    if (!atlas || atlasBytes < 2 * PER_COAT * sizeof(Frame))
        return false;
    frames = (const Frame*)atlas;
    DWORD rigSize = 0;
    bones = resource(105, &rigSize);
    if (!bones || rigSize < sizeof(model::Rig) * PER_COAT)
        return false;
    poses = (const model::Rig*)bones;
    for (int i = 0; i < PER_COAT; i++)
        if (poses[i].overlay > rigSize || poses[i].bytes > rigSize - poses[i].overlay)
            return false;
    for (int i = 0; i < PER_COAT * 2; i++) {
        auto& f = frames[i];
        if (f.offset >= atlasBytes || f.size > atlasBytes - f.offset || f.size < 24 ||
            memcmp(atlas + f.offset, "\x89PNG", 4))
            return false;
    }
    return true;
}
// Read a bounded set of frames on demand. A GDI+ image owns its stream until it is disposed.
struct Picture {
    int index = -1, ox = 0, oy = 0;
    IStream* stream = nullptr;
    Bitmap* image = nullptr;
    void clear() {
        delete image;
        image = nullptr;
        if (stream)
            stream->Release();
        stream = nullptr;
        index = -1;
    }
};
static Picture cache[80];
static Bitmap* picture(int idx) {
    if (idx < 0 || idx >= 2 * PER_COAT)
        return nullptr;
    auto& entry = cache[idx % 80];
    if (entry.index != idx) {
        entry.clear();
        const Frame& f = frames[idx];
        entry.ox = f.originX;
        entry.oy = f.originY;
        int preset = idx / PER_COAT;
        if (!(style.look[preset] == model::Look::preset(preset))) {
            entry.image =
                customized(idx, style.look[preset], poses[idx % PER_COAT].heading, entry.ox, entry.oy);
            if (entry.image)
                entry.index = idx;
            return entry.image;
        }
        entry.stream = SHCreateMemStream(atlas + f.offset, f.size);
        if (!entry.stream)
            return nullptr;
        entry.image = Bitmap::FromStream(entry.stream, FALSE);
        if (!entry.image || entry.image->GetLastStatus() != Ok) {
            entry.clear();
            return nullptr;
        }
        entry.index = idx;
    }
    return entry.image;
}
struct Surface {
    HDC dc = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ old = nullptr;
    void* data = nullptr;
    int width = 0, height = 0;
    void close() {
        if (dc) {
            SelectObject(dc, old);
            DeleteObject(dib);
            DeleteDC(dc);
        }
        dc = nullptr;
        data = nullptr;
        width = height = 0;
    }
    bool ensure(int w, int h) {
        if (w <= width && h <= height && dc)
            return true;
        close();
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = -h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        dc = CreateCompatibleDC(nullptr);
        dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &data, nullptr, 0);
        if (!dc || !dib) {
            close();
            return false;
        }
        old = SelectObject(dc, dib);
        width = w;
        height = h;
        return true;
    }
    ~Surface() { close(); }
};
static Surface surface;
static void hideCat() {
    ShowWindow(layer, SW_HIDE);
    visible = false;
    previousFrame = -1;
}
static bool paintCat(double unit, RECT r, BYTE opacity = 255) {
    double phase = cat.phase();
    if (cat.action == Roll && cat.reverse)
        phase = 1. - phase;
    int idx = frameIndex(cat.action, phase, cat.heading, coat);
    Bitmap* bitmap = picture(idx);
    if (!bitmap)
        return false;
    const Frame& f = frames[idx];
    double scale = unit / 68., gx = cat.x, gy = cat.y;
    int w = (int)ceil(bitmap->GetWidth() * scale), h = (int)ceil(bitmap->GetHeight() * scale);
    if (cat.action == Drag) {
        gx = cat.px - f.pawX * scale;
        gy = cat.py - f.pawY * scale;
    }
    if (cat.action == Left || cat.action == Right || cat.action == Both) {
        double s = limit((phase - .12) * 3.2, 0., 1.) * limit((1. - phase) * 3.2, 0., 1.);
        s = s * s * (3. - 2. * s);
        double dx = cat.px - f.pawX * scale - gx, dy = cat.py - f.pawY * scale - gy;
        s *= PetState::swatReach(dx, dy, unit, dot);
        gx += dx * s;
        gy += dy * s;
    }
    POINT pos = {(LONG)limit(round(gx - cache[idx % 80].ox * scale), r.left, r.right - w),
                 (LONG)limit(round(gy - cache[idx % 80].oy * scale), r.top, r.bottom - h)};
    if (previousFrame == idx && previousScale == scale && previousAlpha == opacity && visible) {
        if (previousX != pos.x || previousY != pos.y)
            SetWindowPos(layer, HWND_TOPMOST, pos.x, pos.y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    } else {
        if (!surface.ensure((w + 63) & ~63, (h + 63) & ~63))
            return false;
        {
            Bitmap target(surface.width, surface.height, surface.width * 4, PixelFormat32bppPARGB,
                          (BYTE*)surface.data);
            Graphics g(&target);
            g.SetCompositingMode(CompositingModeSourceCopy);
            g.Clear(Color(0, 0, 0, 0));
            g.SetInterpolationMode(InterpolationModeBilinear);
            g.SetPixelOffsetMode(PixelOffsetModeHalf);
            if (g.DrawImage(bitmap, Rect(0, 0, w, h), 0, 0, (int)bitmap->GetWidth(),
                            (int)bitmap->GetHeight(), UnitPixel) != Ok)
                return false;
        }
        SIZE size = {w, h};
        POINT zero = {};
        BLENDFUNCTION blend = {AC_SRC_OVER, 0, opacity, AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(layer, nullptr, &pos, &size, surface.dc, &zero, 0, &blend, ULW_ALPHA))
            return false;
        previousFrame = idx;
        previousScale = scale;
        previousAlpha = opacity;
        if (!visible && !testing) {
            SetWindowPos(layer, HWND_TOPMOST, pos.x, pos.y, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
            visible = true;
        }
    }
    previousX = pos.x;
    previousY = pos.y;
    return true;
}
static bool paths() {
    wchar_t root[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, exe, MAX_PATH) ||
        !SHGetSpecialFolderPathW(nullptr, root, CSIDL_LOCAL_APPDATA, TRUE))
        return false;
    if (!PathCombineW(ini, root, L"PurrsorWin"))
        return false;
    if (!testing)
        CreateDirectoryW(ini, nullptr);
    if (!PathAppendW(ini, L"settings.ini"))
        return false;
    return SHGetSpecialFolderPathW(nullptr, root, CSIDL_STARTUP, FALSE) &&
           PathCombineW(shortcut, root, L"Purrsor for Windows.lnk");
}
static bool starts() {
    return GetFileAttributesW(shortcut) != INVALID_FILE_ATTRIBUTES;
}
static bool startup(bool on) {
    if (!on)
        return !starts() || DeleteFileW(shortcut);
    IShellLinkW* link = nullptr;
    IPersistFile* file = nullptr;
    HRESULT hr =
        CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&link);
    if (SUCCEEDED(hr))
        hr = link->SetPath(exe);
    if (SUCCEEDED(hr))
        hr = link->SetArguments(L"--startup");
    if (SUCCEEDED(hr))
        hr = link->SetDescription(L"Purrsor for Windows");
    if (SUCCEEDED(hr))
        hr = link->QueryInterface(IID_IPersistFile, (void**)&file);
    if (SUCCEEDED(hr))
        hr = file->Save(shortcut, TRUE);
    if (file)
        file->Release();
    if (link)
        link->Release();
    return SUCCEEDED(hr) && starts();
}
static void chooseLanguage() {
    zh = language == 1 || (language == 0 && PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE);
}
static void load() {
    auto read = [](const wchar_t* key, int def, int max) {
        UINT v = GetPrivateProfileIntW(L"Purrsor", key, def, ini);
        return v <= (UINT)max ? (int)v : def;
    };
    language = read(L"Language", 0, 2);
    coat = read(L"Coat", 0, 1);
    sizeChoice = read(L"Size", 1, 4);
    chase = read(L"Chase", 1, 2);
    sound = read(L"Sound", 1, 1);
    naps = read(L"Naps", 1, 1);
    dot = read(L"Dot", 0, 1);
    hideWhileTyping = read(L"HideWhileTyping", 1, 1);
    appearanceSettings(false, ini, sizeChoice);
    chooseLanguage();
}
static void save() {
    if (testing)
        return;
    auto write = [](const wchar_t* key, int v) {
        wchar_t n[12];
        swprintf(n, 12, L"%d", v);
        WritePrivateProfileStringW(L"Purrsor", key, n, ini);
    };
    write(L"Language", language);
    write(L"Coat", coat);
    write(L"Size", sizeChoice);
    write(L"Chase", chase);
    write(L"Sound", sound);
    write(L"Naps", naps);
    write(L"Dot", dot);
    write(L"HideWhileTyping", hideWhileTyping);
    appearanceSettings(true, ini, sizeChoice);
}
// Only the optional amber dot changes the session's normal arrow. Its helper
// owns the original cursor copy, so it can restore it even if the app crashes.
static HANDLE guardStop = nullptr, guardProcess = nullptr;
static HCURSOR makeDot(unsigned core, unsigned edge, int mode) {
    Surface cursor;
    int side = GetSystemMetrics(SM_CXCURSOR);
    if (side < 16 || !cursor.ensure(side, side))
        return nullptr;
    int mid = side / 2;
    double radius = side * .185;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            double r = hypot(x - mid, y - mid);
            unsigned color = core;
            if (mode == 0)
                color = r < radius * .64   ? core
                        : r < radius * .84 ? edge
                                           : (model::luminosity(edge) < .5f ? 0xffffff : 0x101010);
            if (mode == 1)
                color = model::mix(core, edge, (int)limit((r / radius - .53) * 550, 0, 256));
            ((unsigned*)cursor.data)[y * side + x] = r > radius ? 0 : 0xff000000 | color;
        }
    SelectObject(cursor.dc, cursor.old);
    HBITMAP mask = CreateBitmap(side, side, 1, 1, nullptr);
    if (!mask)
        return nullptr;
    ICONINFO info = {FALSE, (DWORD)mid, (DWORD)mid, mask, cursor.dib};
    HCURSOR icon = CreateIconIndirect(&info);
    DeleteObject(mask);
    return icon;
}
static int guardMain(HANDLE parent, HANDLE done, HANDLE ready, unsigned core, unsigned edge, int mode) {
    HANDLE handles[2] = {done, parent};
    if (WaitForMultipleObjects(2, handles, FALSE, 0) != WAIT_TIMEOUT)
        return 1;
    HCURSOR old = (HCURSOR)CopyImage(LoadCursorW(nullptr, IDC_ARROW), IMAGE_CURSOR, 0, 0, 0);
    if (!old)
        return 2;
    HCURSOR icon = makeDot(core, edge, mode);
    if (!icon || !SetSystemCursor(icon, 32512)) {
        DestroyCursor(old);
        return 3;
    }
    if (SetEvent(ready))
        WaitForMultipleObjects(2, handles, FALSE, INFINITE);
    // Do not reset the other cursors when a copy of the arrow is available.
    if (SetSystemCursor(old, 32512))
        return 0;
    return SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0) ? 0 : 4;
}
static bool setDot(bool enabled) {
    if (testing)
        return !enabled;
    if (guardProcess) {
        if (enabled && WaitForSingleObject(guardProcess, 0) == WAIT_TIMEOUT)
            return true;
        SetEvent(guardStop);
        if (WaitForSingleObject(guardProcess, 3000) != WAIT_OBJECT_0)
            return false;
        DWORD result = 1;
        GetExitCodeProcess(guardProcess, &result);
        CloseHandle(guardStop);
        CloseHandle(guardProcess);
        guardStop = nullptr;
        guardProcess = nullptr;
        if (result && !SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0))
            return false;
    }
    if (!enabled)
        return true;
    HANDLE parent = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &parent,
                         SYNCHRONIZE, TRUE, 0))
        return false;
    SECURITY_ATTRIBUTES security = {sizeof(security), nullptr, TRUE};
    HANDLE stop = CreateEventW(&security, TRUE, FALSE, nullptr),
           ready = CreateEventW(&security, TRUE, FALSE, nullptr);
    wchar_t cmd[2 * MAX_PATH] = {};
    swprintf(cmd, 2 * MAX_PATH, L"\"%ls\" --cursor-guard %llu %llu %llu %u %u %u", exe,
             (unsigned long long)(uintptr_t)parent, (unsigned long long)(uintptr_t)stop,
             (unsigned long long)(uintptr_t)ready, style.dot, style.outline(), (unsigned)style.edge);
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi = {};
    BOOL ok =
        stop && ready && CreateProcessW(exe, cmd, nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi);
    CloseHandle(parent);
    if (ok) {
        CloseHandle(pi.hThread);
        HANDLE waits[2] = {ready, pi.hProcess};
        if (WaitForMultipleObjects(2, waits, FALSE, 4000) == WAIT_OBJECT_0) {
            CloseHandle(ready);
            guardStop = stop;
            guardProcess = pi.hProcess;
            return true;
        }
        SetEvent(stop);
        CloseHandle(pi.hProcess);
    }
    if (stop)
        CloseHandle(stop);
    if (ready)
        CloseHandle(ready);
    return false;
}
static IMMDeviceEnumerator* devices = nullptr;
static IAudioEndpointVolume* endpoint = nullptr;
static float previousVolume = -1;
static double checkVolumeAt = 0, refreshDeviceAt = 0;
static bool volumeChanged(double now) {
    if (!sound || testing || now < checkVolumeAt)
        return false;
    checkVolumeAt = now + .14;
    if (now >= refreshDeviceAt) {
        refreshDeviceAt = now + 4;
        if (endpoint) {
            endpoint->Release();
            endpoint = nullptr;
        }
        if (!devices)
            CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                             __uuidof(IMMDeviceEnumerator), (void**)&devices);
        IMMDevice* device = nullptr;
        if (devices && SUCCEEDED(devices->GetDefaultAudioEndpoint(eRender, eMultimedia, &device))) {
            device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr,
                             (void**)&endpoint);
            device->Release();
        }
    }
    float level;
    BOOL mute;
    if (!endpoint || FAILED(endpoint->GetMasterVolumeLevelScalar(&level)) ||
        FAILED(endpoint->GetMute(&mute)))
        return false;
    if (mute)
        level = 0;
    bool changed = previousVolume >= 0 && fabs(level - previousVolume) > .001;
    previousVolume = level;
    return changed;
}
static void playSound(Action action) {
    if (sound && !testing && (action == Meow || action == Purr))
        PlaySoundW((LPCWSTR)resource(action == Meow ? 102 : 103), nullptr,
                   SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
static void schedule(UINT ms) {
    if (interval == ms)
        return;
    if (interval)
        KillTimer(panel, 1);
    interval = ms;
    if (ms)
        SetTimer(panel, 1, ms, nullptr);
}
static UINT monitorDpi(HMONITOR mon) {
    UINT dx = 96, dy = 96;
    if (FAILED(GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &dx, &dy)))
        return 96;
    return dx;
}
#include "toy.h"
static void tick() {
    if (paused)
        return;
    POINT p;
    CURSORINFO ci = {sizeof(ci)};
    if (!GetCursorPos(&p) || !GetCursorInfo(&ci) || !(ci.flags & CURSOR_SHOWING) ||
        (ci.flags & CURSOR_SUPPRESSED)) {
        presence.lostCursor();
        if (visible)
            hideCat();
        toy::suspend();
        presses = 0;
        wheel = 0;
        cat.release();
        schedule(65);
        return;
    }
    double now = seconds(), dt = now - lastTick;
    lastTick = now;
    HMONITOR mon = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST);
    static HMONITOR prev = nullptr;
    static double density = 1;
    if (mon != prev || density == 0 || dt > .4) {
        density = monitorDpi(mon) / 96.;
        prev = mon;
    }

    double unit = 40.5 * limit(density, .75, 3.) * (style.size / 100.);
    bool text = ci.hCursor == LoadCursorW(nullptr, IDC_IBEAM);
    bool busy =
        ci.hCursor == LoadCursorW(nullptr, IDC_WAIT) || ci.hCursor == LoadCursorW(nullptr, IDC_APPSTARTING);
    unsigned buttons = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0) |
                       ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) ? 2 : 0) |
                       ((GetAsyncKeyState(VK_MBUTTON) & 0x8000) ? 4 : 0);
    presses |= buttons & ~lastButtons;
    lastButtons = buttons;
    toy::step(dt, p, (buttons & 1) != 0);
    if (!presence.show(p.x, p.y, presses || wheel, density, now)) {
        schedule(yarnEnabled && toy::ball.active() ? 16 : 65);
        return;
    }
    MONITORINFO mi = {sizeof(mi)};
    if (!GetMonitorInfoW(mon, &mi))
        return;
    int edge = dot ? PetState::edgeSide(p.x, mi.rcMonitor.left, mi.rcMonitor.right, unit) : 0;
    if (!visible || dt > .5)
        cat.reset(p.x, p.y, unit, dot, edge);
    Action old = cat.action;
    if (presses)
        cat.press(presses, p.x, p.y, text);
    if (wheel) {
        cat.reverse = wheel < 0;
        cat.play(Roll);
    }
    presses = 0;
    wheel = 0;
    if (volumeChanged(now))
        cat.play(Meow);
    double rates[] = {.52, 1, 1.75};
    cat.step(dt, p.x, p.y, unit, buttons != 0, naps, busy, rates[chase], dot, edge);
    if (cat.action != old)
        playSound(cat.action);
    BYTE opacity = presence.alpha(now);
    if (!paintCat(unit, mi.rcMonitor, opacity))
        hideCat();
    if (IsWindowVisible(panel) && now - lastPaint > .08) {
        RECT r = {px(320), px(4), px(498), px(124)};
        InvalidateRect(panel, &r, FALSE);
        lastPaint = now;
    }
    schedule(opacity < 255 || (yarnEnabled && toy::ball.active()) ? 16
             : cat.action == Nap                                  ? 85
             : cat.action == Sit                                  ? 48
             : (cat.action == Idle && cat.rest > .35)             ? 34
                                                                  : 16);
}
// Listen only while this option is enabled. Raw input never suppresses input
// to the foreground app and is independent of our mouse registration.
static bool keyboardInput(bool enabled) {
    if (testing || enabled == keyboardActive)
        return true;
    RAWINPUTDEVICE keyboard = {1, 6, static_cast<DWORD>(enabled ? RIDEV_INPUTSINK : RIDEV_REMOVE),
                               enabled ? panel : nullptr};
    if (!RegisterRawInputDevices(&keyboard, 1, sizeof(keyboard)))
        return false;
    keyboardActive = enabled;
    return true;
}
static bool typingKey(const RAWKEYBOARD& key, bool shortcut) {
    if (shortcut || (key.Flags & RI_KEY_BREAK) || key.Message != WM_KEYDOWN)
        return false;
    // Only text entry and editing. Ignore modifiers, navigation, media and
    // function keys. Do not translate characters or store any key events.
    USHORT v = key.VKey;
    return (v >= 'A' && v <= 'Z') || (v >= '0' && v <= '9') || (v >= VK_NUMPAD0 && v <= VK_DIVIDE) ||
           (v >= VK_OEM_1 && v <= VK_OEM_3) || (v >= VK_OEM_4 && v <= VK_OEM_8) || v == VK_OEM_102 ||
           v == VK_BACK || v == VK_DELETE || v == VK_SPACE || v == VK_TAB || v == VK_RETURN ||
           v == VK_PROCESSKEY || v == VK_PACKET;
}
static void rawInput(LPARAM lp) {
    if (paused)
        return;
    RAWINPUT raw = {};
    UINT n = sizeof(raw);
    if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, &raw, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1)
        return;
    if (raw.header.dwType == RIM_TYPEKEYBOARD && keyboardActive && hideWhileTyping) {
        bool shortcut = (GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_MENU) |
                         GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) &
                        0x8000;
        if (!typingKey(raw.data.keyboard, shortcut))
            return;
        POINT p;
        if (GetCursorPos(&p))
            presence.typed(p.x, p.y);
        else
            presence.lostCursor();
        presses = 0;
        wheel = 0;
        cat.release();
        if (visible)
            hideCat();
        return;
    }
    if (raw.header.dwType != RIM_TYPEMOUSE)
        return;
    USHORT f = raw.data.mouse.usButtonFlags;
    if (f & RI_MOUSE_LEFT_BUTTON_DOWN)
        presses |= 1;
    if (f & RI_MOUSE_RIGHT_BUTTON_DOWN)
        presses |= 2;
    if (f & RI_MOUSE_MIDDLE_BUTTON_DOWN)
        presses |= 4;
    if (f & (RI_MOUSE_WHEEL | RI_MOUSE_HWHEEL))
        wheel = (SHORT)raw.data.mouse.usButtonData;
    if (interval > 16) {
        schedule(16);
        PostMessageW(panel, WM_TIMER, 1, 0);
    }
}
static HWND control(int id) {
    return GetDlgItem(panel, id);
}
static void label(int id, const wchar_t* s) {
    SetWindowTextW(control(id), s);
}
static void checked(int id, bool on) {
    SendDlgItemMessageW(panel, id, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
}
static void options(int id, int selected, const wchar_t* const* names, int count) {
    HWND c = control(id);
    SendMessageW(c, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < count; i++)
        SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)names[i]);
    SendMessageW(c, CB_SETCURSEL, selected, 0);
}
static void trayUpdate(bool create) {
    if (testing)
        return;
    tray.cbSize = sizeof(tray);
    tray.hWnd = panel;
    tray.uID = 1;
    tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    tray.uCallbackMessage = TRAY;
    tray.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wcscpy(tray.szTip, paused ? tr(L"Purrsor · 已暂停", L"Purrsor · Paused")
                              : tr(L"Purrsor · 猫咪光标", L"Purrsor · Cat cursor"));
    Shell_NotifyIconW(create ? NIM_ADD : NIM_MODIFY, &tray);
}
namespace editor {
static void update();
}
static void translate() {
    chooseLanguage();
    SetWindowTextW(panel, tr(L"Purrsor  ·  猫咪光标", L"Purrsor  ·  Cat cursor"));
    const wchar_t* languages[] = {tr(L"跟随系统", L"Follow system"), L"简体中文", L"English"};
    const wchar_t* cats[] = {tr(L"黑猫", L"Black cat"), tr(L"橘猫", L"Orange cat")};
    wchar_t custom[12];
    swprintf(custom, 12, L"%d%%", style.size);
    const wchar_t* sizes[] = {L"72%", L"100%", L"125%", L"150%", L"200%", custom};
    int current = 5;
    for (int i = 0; i < 5; i++)
        if (presetSizes[i] == style.size)
            current = i;
    const wchar_t* speeds[] = {tr(L"紧跟", L"Close"), tr(L"自然", L"Natural"), tr(L"悠闲", L"Relaxed")};
    options(Language, language, languages, 3);
    options(Coat, coat, cats, 2);
    options(CatSize, current, sizes, current == 5 ? 6 : 5);
    options(Chase, chase, speeds, 3);
    label(Sounds, tr(L"猫叫和呼噜声", L"Meows and purring"));
    checked(Sounds, sound);
    label(Naps, tr(L"空闲时打盹", L"Nap when idle"));
    checked(Naps, naps);
    label(Startup, tr(L"登录时启动", L"Start at sign-in"));
    checked(Startup, starts());
    label(Dot, tr(L"用光标点替换箭头", L"Replace arrow with dot"));
    checked(Dot, dot);
    label(HideWhileTyping, tr(L"输入时隐藏小猫", L"Hide while typing"));
    checked(HideWhileTyping, hideWhileTyping);
    label(Pause, paused ? tr(L"恢复跟随", L"Resume") : tr(L"暂停跟随", L"Pause"));
    label(Quit, tr(L"退出", L"Quit"));
    label(Hide, tr(L"收起到托盘", L"Hide to tray"));
    label(TestSwat, tr(L"拍爪", L"Swat"));
    label(TestPurr, tr(L"撒娇", L"Purr"));
    label(TestRoll, tr(L"翻滚", L"Roll"));
    label(TestMeow, tr(L"喵叫", L"Meow"));
    label(TestSpin, tr(L"转圈", L"Spin"));
    label(AppearanceButton, tr(L"编辑外观…", L"Appearance…"));
    label(YarnButton, tr(L"桌面毛线球", L"Ball of yarn"));
    checked(YarnButton, yarnEnabled);
    label(RecallYarn, tr(L"找回", L"Recall"));
    EnableWindow(control(RecallYarn), yarnEnabled && !paused);
    editor::update();
    trayUpdate(false);
    InvalidateRect(panel, nullptr, TRUE);
}
static HFONT font(int height, int weight) {
    return CreateFontW(-px(height), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                       L"Microsoft YaHei UI");
}
static void fonts() {
    if (bodyFont)
        DeleteObject(bodyFont);
    if (boldFont)
        DeleteObject(boldFont);
    if (titleFont)
        DeleteObject(titleFont);
    bodyFont = font(14, 400);
    boldFont = font(14, 600);
    titleFont = font(31, 700);
}
static void layout() {
    fonts();
    auto child = [](int id, const wchar_t* type, DWORD style, int x, int y, int w, int h) {
        HWND c = control(id);
        if (!c)
            c = CreateWindowExW(0, type, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | style, 0, 0, 0, 0, panel,
                                (HMENU)(INT_PTR)id, inst, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)bodyFont, TRUE);
        MoveWindow(c, px(x), px(y), px(w), px(h), TRUE);
    };
    for (int i = 0; i < 4; ++i)
        child(Language + i, L"COMBOBOX", CBS_DROPDOWNLIST | WS_VSCROLL, 26 + 238 * (i % 2),
              151 + 65 * (i / 2), 218, 194);
    for (int i = 0; i < 4; ++i)
        child(Sounds + i, L"BUTTON", BS_AUTOCHECKBOX, 26 + 238 * (i % 2), 262 + 37 * (i / 2), 218, 26);
    for (int i = 0; i < 5; ++i)
        child(TestSwat + i, L"BUTTON", BS_PUSHBUTTON, 26 + i * 93, 408, 85, 34);
    child(AppearanceButton, L"BUTTON", BS_PUSHBUTTON, 210, 23, 118, 32);
    child(YarnButton, L"BUTTON", BS_AUTOCHECKBOX, 26, 342, 132, 26);
    child(RecallYarn, L"BUTTON", BS_PUSHBUTTON, 164, 340, 80, 28);
    child(HideWhileTyping, L"BUTTON", BS_AUTOCHECKBOX, 264, 342, 218, 26);
    child(Quit, L"BUTTON", BS_PUSHBUTTON, 26, 506, 80, 37);
    child(Pause, L"BUTTON", BS_PUSHBUTTON, 227, 506, 105, 37);
    child(Hide, L"BUTTON", BS_DEFPUSHBUTTON, 343, 506, 139, 37);
    translate();
}
static void drawPanel(HDC dc) {
    RECT r = {0, 0, px(W), px(H)};
    FillRect(dc, &r, white);
    r.top = px(486);
    FillRect(dc, &r, paper);
    HBRUSH divider = CreateSolidBrush(RGB(229, 228, 221));
    for (int y : {112, 253, 378, 486}) {
        r = {px(26), px(y), px(482), px(y) + 1};
        FillRect(dc, &r, divider);
    }
    DeleteObject(divider);
    SetBkMode(dc, TRANSPARENT);
    const COLORREF dark = RGB(37, 35, 31), grey = RGB(100, 95, 87);
    auto text = [dc](int x, int y, int w, HFONT face, COLORREF col, const wchar_t* s) {
        auto prior = SelectObject(dc, face);
        SetTextColor(dc, col);
        RECT a = {px(x), px(y), px(x + w), px(y + 42)};
        DrawTextW(dc, s, -1, &a, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, prior);
    };
    text(26, 16, 245, titleFont, dark, L"Purrsor");
    text(26, 62, 311, bodyFont, grey,
         tr(L"移动鼠标，小猫会追着你跑。", L"Move your mouse to start a chase."));
    r = {px(26), px(95), px(69), px(99)};
    auto accent = CreateSolidBrush(RGB(238, 171, 41));
    FillRect(dc, &r, accent);
    DeleteObject(accent);
    double t = seconds();
    Action a = paused ? Nap : (cat.action == Idle ? Idle : cat.action);
    int i = frameIndex(a, fmod(t / motions[a].duration, 1.), 135, coat);
    if (auto image = picture(i)) {
        Graphics g(dc);
        double ratio = limit(1.0 / fmax(image->GetWidth() / 135., image->GetHeight() / 95.), 0., 1.);
        int w = px((int)(image->GetWidth() * ratio)), h = px((int)(image->GetHeight() * ratio));
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.DrawImage(image, px(413) - w / 2, px(56) - h / 2, w, h);
    }
    text(26, 128, 218, boldFont, dark, tr(L"语言", L"Language"));
    text(264, 128, 218, boldFont, dark, tr(L"猫咪", L"Character"));
    text(26, 193, 218, boldFont, dark, tr(L"大小", L"Size"));
    text(264, 193, 218, boldFont, dark, tr(L"跟随距离", L"Follow distance"));
    text(26, 380, 440, boldFont, dark, tr(L"试试这些动作", L"Try a trick"));
    text(26, 450, 462, bodyFont, grey,
         hotkey ? tr(L"Ctrl + Alt + P 暂停或恢复。关闭窗口后继续在托盘运行。",
                     L"Ctrl + Alt + P to pause. Closing this window keeps the cat in the tray.")
                : tr(L"右键单击托盘猫咪图标，即可暂停或恢复。",
                     L"Right-click the cat in the tray to pause or resume."));
}
static void bringForward() {
    ShowWindow(panel, SW_RESTORE);
    SetForegroundWindow(panel);
}
static void failure(const wchar_t* s) {
    MessageBoxW(panel, s, L"Purrsor", MB_ICONWARNING | MB_OK);
}
static void command(int id, int notification = 0);
#include "editor.h"
static void command(int id, int notification) {
    if (id >= Language && id <= Chase) {
        if (notification != CBN_SELCHANGE)
            return;
        int v = (int)SendMessageW(control(id), CB_GETCURSEL, 0, 0);
        if (v < 0)
            return;
        if (id == Language)
            language = v;
        if (id == Coat)
            coat = v;
        if (id == CatSize && v < 5) {
            sizeChoice = v;
            style.size = presetSizes[v];
        }
        if (id == Chase)
            chase = v;
    } else if (id >= TestSwat && id <= TestSpin) {
        if (paused)
            return;
        const Action actions[] = {Left, Purr, Roll, Meow, Spin};
        presses = 0;
        auto a = actions[id - TestSwat];
        cat.play(a);
        playSound(a);
        schedule(16);
        return;
    } else
        switch (id) {
        case AppearanceButton:
            if (!IsWindowVisible(panel))
                bringForward();
            editor::open();
            return;
        case YarnButton:
            yarnEnabled = !yarnEnabled;
            if (yarnEnabled)
                toy::recall();
            else
                toy::suspend();
            break;
        case RecallYarn:
            toy::recall();
            return;
        case Settings:
            bringForward();
            return;
        case Hide:
        case IDCANCEL:
            if (editor::window)
                ShowWindow(editor::window, SW_HIDE);
            ShowWindow(panel, SW_HIDE);
            return;
        case Quit:
            DestroyWindow(panel);
            return;
        case Sounds:
            sound = !sound;
            if (!sound)
                PlaySoundW(nullptr, nullptr, 0);
            else
                playSound(Meow);
            break;
        case Naps:
            naps = !naps;
            break;
        case Startup:
            if (!startup(!starts()))
                failure(tr(L"无法更新当前用户的启动文件夹。",
                           L"Could not update the current user's Startup folder."));
            break;
        case Dot:
            if (paused || setDot(!dot))
                dot = !dot;
            else
                failure(tr(L"无法切换箭头，请检查 Windows 光标设置。",
                           L"Could not change the pointer. Check the Windows cursor settings."));
            break;
        case HideWhileTyping:
            if (paused || keyboardInput(!hideWhileTyping)) {
                hideWhileTyping = !hideWhileTyping;
                if (!hideWhileTyping && presence.typing)
                    presence.reveal(seconds());
            } else
                failure(tr(L"无法更改输入时隐藏设置。", L"Could not change the typing setting."));
            break;
        case Pause:
            paused = !paused;
            if (paused) {
                keyboardInput(false);
                presence = {};
                schedule(0);
                hideCat();
                toy::suspend();
                setDot(false);
                PlaySoundW(nullptr, nullptr, 0);
            } else {
                if (dot && !setDot(true))
                    dot = false;
                if (hideWhileTyping && !keyboardInput(true))
                    hideWhileTyping = false;
                presses = 0;
                lastButtons = 0;
                wheel = 0;
                lastTick = 0;
                schedule(16);
            }
            break;
        default:
            return;
        }
    save();
    translate();
}
static void trayMenu() {
    HMENU m = CreatePopupMenu();
    auto item = [m](UINT id, const wchar_t* title, bool on = false) {
        AppendMenuW(m, MF_STRING | (on ? MF_CHECKED : 0), id, title);
    };
    item(Settings, tr(L"打开设置…", L"Settings…"));
    SetMenuDefaultItem(m, Settings, FALSE);
    item(AppearanceButton, tr(L"编辑外观…", L"Appearance…"));
    item(YarnButton, tr(L"桌面毛线球", L"Ball of yarn"), yarnEnabled);
    if (yarnEnabled && !paused)
        item(RecallYarn, tr(L"找回毛线球", L"Bring yarn back"));
    item(Pause, paused ? tr(L"恢复跟随", L"Resume") : tr(L"暂停跟随", L"Pause"));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    item(Sounds, tr(L"音效", L"Sounds"), sound);
    item(Naps, tr(L"打盹", L"Naps"), naps);
    item(Dot, tr(L"自定义光标点", L"Custom dot"), dot);
    item(HideWhileTyping, tr(L"输入时隐藏小猫", L"Hide while typing"), hideWhileTyping);
    item(Startup, tr(L"登录时启动", L"Start at sign-in"), starts());
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    item(Quit, tr(L"退出 Purrsor", L"Quit Purrsor"));
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(panel);
    int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, panel, nullptr);
    DestroyMenu(m);
    PostMessageW(panel, WM_NULL, 0, 0);
    if (id)
        command(id);
}
static LRESULT CALLBACK handler(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == taskbarMessage && taskbarMessage && !testing) {
        trayUpdate(true);
        return 0;
    }
    switch (msg) {
    case WM_COMMAND:
        command(LOWORD(wp), HIWORD(wp));
        return 0;
    case WM_HOTKEY:
        if (wp == 1)
            command(Pause);
        return 0;
    case WM_TIMER:
        if (wp == 1 && !testing)
            tick();
        return 0;
    case WM_INPUT:
        rawInput(lp);
        break;
    case WM_DPICHANGED:
        if (panel && bodyFont) {
            auto r = (RECT*)lp;
            dpi = HIWORD(wp);
            SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            layout();
            return 0;
        }
        break;
    case WM_DISPLAYCHANGE:
        if (yarnEnabled)
            toy::recall();
        lastTick = 0;
        break;
    case WM_SETTINGCHANGE:
        if (panel && bodyFont && language == 0 && lp && !lstrcmpiW((LPCWSTR)lp, L"intl"))
            translate();
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        SetTextColor((HDC)wp, RGB(37, 35, 31));
        SetBkColor((HDC)wp, RGB(255, 255, 255));
        return (LRESULT)white;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        if (bodyFont)
            drawPanel(dc);
        EndPaint(w, &ps);
        return 0;
    }
    case TRAY:
        if (lp == WM_RBUTTONUP)
            trayMenu();
        else if (lp == WM_LBUTTONUP)
            bringForward();
        return 0;
    case WM_CLOSE:
        command(Hide);
        return 0;
    case STOP:
        DestroyWindow(w);
        return 0;
    case WM_ENDSESSION:
        if (wp)
            setDot(false);
        break;
    case WM_DESTROY:
        keyboardInput(false);
        schedule(0);
        setDot(false);
        if (!testing) {
            UnregisterHotKey(w, 1);
            Shell_NotifyIconW(NIM_DELETE, &tray);
        }
        if (toy::grip) {
            DestroyWindow(toy::grip);
            toy::grip = nullptr;
        }
        if (toy::window) {
            DestroyWindow(toy::window);
            toy::window = nullptr;
        }
        if (layer)
            DestroyWindow(layer);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
static bool makeWindows() {
    dpi = GetDpiForSystem();
    WNDCLASSW wc = {};
    wc.lpfnWndProc = handler;
    wc.lpszClassName = CLASS_NAME;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    if (!RegisterClassW(&wc))
        return false;
    white = CreateSolidBrush(RGB(255, 255, 255));
    paper = CreateSolidBrush(RGB(247, 246, 242));
    DWORD flags = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT r = {0, 0, px(W), px(H)};
    AdjustWindowRectExForDpi(&r, flags, FALSE, 0, dpi);
    int w = r.right - r.left, h = r.bottom - r.top;
    panel = CreateWindowExW(0, CLASS_NAME, L"Purrsor", flags, (GetSystemMetrics(SM_CXSCREEN) - w) / 2,
                            (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, nullptr, nullptr, inst, nullptr);
    layer = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOPMOST |
                                WS_EX_TRANSPARENT,
                            L"STATIC", L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, inst, nullptr);
    if (!panel || !layer || !toy::create())
        return false;
    if (!testing) {
        taskbarMessage = RegisterWindowMessageW(L"TaskbarCreated");
        trayUpdate(true);
        hotkey = RegisterHotKey(panel, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'P') != FALSE;
        RAWINPUTDEVICE mouse = {1, 2, RIDEV_INPUTSINK, panel};
        RegisterRawInputDevices(&mouse, 1, sizeof(mouse));
        if (hideWhileTyping && !keyboardInput(true))
            hideWhileTyping = false;
    }
    layout();
    return control(Language) && control(Hide);
}
static int selfTest() {
    if (!loadAtlas() || !resource(102) || !resource(103))
        return 11;
    if (!makeWindows())
        return 12;
    for (int v : {1, 2, 0}) {
        SendMessageW(control(Language), CB_SETCURSEL, v, 0);
        command(Language, CBN_SELCHANGE);
        if (language != v || (v == 1 && !zh) || (v == 2 && zh))
            return 13;
        wchar_t title[128];
        GetWindowTextW(control(Sounds), title, 128);
        if (wcscmp(title, tr(L"猫叫和呼噜声", L"Meows and purring")))
            return 14;
    }
    for (int i = 0; i < 2 * PER_COAT; i++)
        if (!picture(i))
            return 15;
    MONITORINFO mi = {sizeof(mi)};
    if (!GetMonitorInfoW(MonitorFromPoint(POINT{480, 300}, MONITOR_DEFAULTTOPRIMARY), &mi))
        return 16;
    cat.reset(480, 300, 40.5);
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < ActionCount; ++i) {
            coat = j;
            cat.action = (Action)i;
            cat.time = motions[i].duration * .45;
            if (!paintCat(40.5, mi.rcMonitor))
                return 16;
            bool ink = false;
            for (int k = 0; k < surface.width * surface.height; k++)
                if (((unsigned*)surface.data)[k] >> 24) {
                    ink = true;
                    break;
                }
            if (!ink)
                return 17;
        }
    for (auto& e : cache)
        e.clear();
    for (int k = 0; k < 2; ++k) {
        coat = k;
        style.look[k].pattern = k + 1;
        style.look[k].shape[2] = 130;
        for (int a = 0; a < ActionCount; ++a) {
            cat.action = (Action)a;
            cat.time = motions[a].duration * .55;
            if (!paintCat(40.5, mi.rcMonitor))
                return 18;
        }
    }
    toy::recall();
    if (!toy::drawWindow())
        return 19;
    DestroyWindow(panel);
    return 0;
}
enum class LaunchMode { Normal, Startup, SelfTest };

// Parse the full command line so Windows handles quoting and whitespace around a single switch.
static LaunchMode launchMode(const wchar_t* commandLine) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(commandLine, &argc);
    if (!argv)
        return LaunchMode::Normal;
    LaunchMode mode = LaunchMode::Normal;
    if (argc == 2) {
        if (!wcscmp(argv[1], L"--startup"))
            mode = LaunchMode::Startup;
        else if (!wcscmp(argv[1], L"--self-test"))
            mode = LaunchMode::SelfTest;
    }
    LocalFree(argv);
    return mode;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR cmd, int) {
    inst = instance;
    unsigned long long parent = 0, stop = 0, ready = 0;
    unsigned core = 0, edge = 0, mode = 0;
    if (swscanf(cmd, L"--cursor-guard %llu %llu %llu %u %u %u", &parent, &stop, &ready, &core, &edge,
                &mode) == 6)
        return guardMain((HANDLE)(uintptr_t)parent, (HANDLE)(uintptr_t)stop, (HANDLE)(uintptr_t)ready, core,
                         edge, mode);
    const auto launch = launchMode(GetCommandLineW());
    testing = launch == LaunchMode::SelfTest;
    if (!paths())
        return 3;

    HANDLE singleton = nullptr;
    if (!testing) {
        singleton = CreateMutexW(nullptr, FALSE, L"Local\\Purrsor-Desktop-Windows-v1");
        if (!singleton)
            return 5;
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            HWND old = FindWindowW(CLASS_NAME, nullptr);
            if (old && launch != LaunchMode::Startup) {
                ShowWindow(old, SW_RESTORE);
                SetForegroundWindow(old);
            }
            return 0;
        }
        load();
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX cc = {sizeof(cc), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&cc);
    GdiplusStartupInput start;
    ULONG_PTR token = 0;
    if (GdiplusStartup(&token, &start, nullptr) != Ok)
        return 6;
    int rc = 0;
    if (testing)
        rc = selfTest();
    else if (!loadAtlas() || !makeWindows()) {
        failure(L"Purrsor could not initialize.");
        rc = 7;
    } else {
        if (dot && !setDot(true)) {
            dot = false;
            save();
            translate();
        }
        if (launch != LaunchMode::Startup)
            bringForward();
        schedule(16);
        MSG msg = {};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            if (editor::window && IsWindowVisible(editor::window) &&
                (msg.hwnd == editor::window || IsChild(editor::window, msg.hwnd)) &&
                IsDialogMessageW(editor::window, &msg))
                continue;
            if (!IsWindowVisible(panel) || !IsDialogMessageW(panel, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }
    setDot(false);
    if (endpoint)
        endpoint->Release();
    if (devices)
        devices->Release();
    for (auto& p : cache)
        p.clear();
    surface.close();
    for (HGDIOBJ obj :
         {(HGDIOBJ)bodyFont, (HGDIOBJ)boldFont, (HGDIOBJ)titleFont, (HGDIOBJ)paper, (HGDIOBJ)white})
        if (obj)
            DeleteObject(obj);
    GdiplusShutdown(token);
    CoUninitialize();
    if (singleton)
        CloseHandle(singleton);
    return rc;
}
