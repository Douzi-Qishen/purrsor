// Run inside the disposable Wine prefix only. This never sends global input.
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <wchar.h>
static DWORD appId;
static HWND settings, overlay, ball, look;
static BOOL CALLBACK examine(HWND h, LPARAM) {
    DWORD owner;
    GetWindowThreadProcessId(h, &owner);
    if (owner != appId)
        return TRUE;
    wchar_t name[128];
    GetClassNameW(h, name, 128);
    if (!lstrcmpW(name, L"PurrsorWindowsSettings"))
        settings = h;
    if (!lstrcmpW(name, L"PurrsorBall"))
        ball = h;
    if (!lstrcmpW(name, L"PurrsorLook"))
        look = h;
    if (!lstrcmpW(name, L"Static") &&
        (GetWindowLongPtrW(h, GWL_EXSTYLE) & (WS_EX_LAYERED | WS_EX_TRANSPARENT)) ==
            (WS_EX_LAYERED | WS_EX_TRANSPARENT))
        overlay = h;
    return TRUE;
}
#define CHECK(condition)                                                                                   \
    if (!(condition)) {                                                                                    \
        printf("FAIL line %d: %s\n", __LINE__, #condition);                                                \
        return __LINE__;                                                                                   \
    }
static int test() {
    for (int i = 0; i < 70; i++) {
        EnumWindows(examine, 0);
        if (settings && overlay && IsWindowVisible(overlay))
            break;
        Sleep(100);
    }
    CHECK(settings && overlay)
    CHECK(!IsWindowVisible(settings))
    CHECK(IsWindowVisible(overlay))
    puts("PASS --startup has a visible click-through overlay and hidden panel");
    PostMessageW(settings, WM_APP + 20, 1, WM_LBUTTONUP);
    Sleep(400);
    CHECK(IsWindowVisible(settings))
    HWND hideTyping = GetDlgItem(settings, 121);
    CHECK(hideTyping && SendMessageW(hideTyping, BM_GETCHECK, 0, 0) == BST_CHECKED)
    SendMessageW(hideTyping, BM_CLICK, 0, 0);
    CHECK(SendMessageW(hideTyping, BM_GETCHECK, 0, 0) == BST_UNCHECKED)
    SendMessageW(hideTyping, BM_CLICK, 0, 0);
    CHECK(SendMessageW(hideTyping, BM_GETCHECK, 0, 0) == BST_CHECKED)
    puts("PASS hide while typing toggles on and off");
    SendMessageW(GetDlgItem(settings, 118), BM_CLICK, 0, 0);
    Sleep(300);
    EnumWindows(examine, 0);
    CHECK(look && IsWindowVisible(look))
    SendMessageW(look, WM_CLOSE, 0, 0);
    CHECK(!IsWindowVisible(look))
    HWND yarn = GetDlgItem(settings, 119);
    if (SendMessageW(yarn, BM_GETCHECK, 0, 0) != BST_CHECKED)
        SendMessageW(yarn, BM_CLICK, 0, 0);
    Sleep(300);
    CHECK(ball && IsWindowVisible(ball))
    puts("PASS appearance window and yarn");
    PostMessageW(settings, WM_COMMAND, 109, 0);
    Sleep(200);
    CHECK(!IsWindowVisible(overlay) && !IsWindowVisible(ball))
    PostMessageW(settings, WM_COMMAND, 109, 0);
    Sleep(300);
    CHECK(IsWindowVisible(overlay))
    CHECK(IsWindowVisible(ball))
    SendMessageW(yarn, BM_CLICK, 0, 0);
    CHECK(!IsWindowVisible(ball))
    puts("PASS tray open, pause and resume");
    wchar_t link[MAX_PATH];
    CHECK(SHGetSpecialFolderPathW(nullptr, link, CSIDL_STARTUP, FALSE))
    wcscat(link, L"\\Purrsor for Windows.lnk");
    CHECK(GetFileAttributesW(link) == INVALID_FILE_ATTRIBUTES)
    SendMessageW(GetDlgItem(settings, 107), BM_CLICK, 0, 0);
    CHECK(GetFileAttributesW(link) != INVALID_FILE_ATTRIBUTES)
    SendMessageW(GetDlgItem(settings, 107), BM_CLICK, 0, 0);
    CHECK(GetFileAttributesW(link) == INVALID_FILE_ATTRIBUTES)
    puts("PASS sign-in shortcut created and removed");
    HWND dot = GetDlgItem(settings, 108);
    {
        DWORD_PTR value = 0;
        CHECK(SendMessageTimeoutW(dot, BM_CLICK, 0, 0, SMTO_ABORTIFHUNG, 6500, &value))
    }
    CHECK(SendMessageW(dot, BM_GETCHECK, 0, 0) == BST_CHECKED)
    PostMessageW(settings, WM_COMMAND, 109, 0);
    Sleep(700);
    CHECK(!IsWindowVisible(overlay))
    PostMessageW(settings, WM_COMMAND, 109, 0);
    Sleep(700);
    CHECK(IsWindowVisible(overlay)) {
        DWORD_PTR value = 0;
        CHECK(SendMessageTimeoutW(dot, BM_CLICK, 0, 0, SMTO_ABORTIFHUNG, 6500, &value))
    }
    CHECK(SendMessageW(dot, BM_GETCHECK, 0, 0) == BST_UNCHECKED)
    puts("PASS dot toggle and pause cycle");
    PostMessageW(settings, WM_CLOSE, 0, 0);
    Sleep(200);
    CHECK(!IsWindowVisible(settings) && IsWindowVisible(overlay))
    puts("PASS close keeps overlay alive");
    return 0;
}
int main() {
    if (!GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version"))
        return 100;
    wchar_t prefix[MAX_PATH] = {};
    if (!GetEnvironmentVariableW(L"PURRSOR_DISPOSABLE_TEST", prefix, MAX_PATH) || lstrcmpW(prefix, L"yes"))
        return 101;
    wchar_t cmd[] = L"build\\Purrsor.exe --startup";
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
        return 102;
    appId = pi.dwProcessId;
    int rc = test();
    if (settings)
        PostMessageW(settings, WM_COMMAND, 110, 0);
    if (WaitForSingleObject(pi.hProcess, 5000) != WAIT_OBJECT_0) {
        TerminateProcess(pi.hProcess, 103);
        if (!rc)
            rc = 103;
    }
    DWORD exitCode;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    printf("Application returned %lu\n", exitCode);
    return rc ? rc : exitCode;
}
