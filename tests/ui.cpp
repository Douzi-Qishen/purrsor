#define wWinMain PurrsorMain
#include "../src/purrsor.cpp"
#undef wWinMain
#include <assert.h>
static void checkLaunchModes() {
    for (auto line : {L"app.exe --startup", L"app.exe --startup ", L"app.exe \t--startup\t  ",
                      L"\"C:\\Program Files\\Purrsor.exe\" \"--startup\"  "})
        assert(launchMode(line) == LaunchMode::Startup);
    for (auto line : {L"app.exe --self-test", L"app.exe --self-test ", L"app.exe  --self-test\t",
                      L"\"C:\\Program Files\\Purrsor.exe\" \"--self-test\" \t"})
        assert(launchMode(line) == LaunchMode::SelfTest);
    for (auto line : {L"app.exe", L"app.exe   ", L"app.exe --startup-extra", L"app.exe --self-testx",
                      L"app.exe --startup extra", L"app.exe --self-test --startup", L"app.exe \"--startup \""})
        assert(launchMode(line) == LaunchMode::Normal);
}

static bool snapshot(const wchar_t* name, bool appearance = false) {
    auto host = appearance ? editor::window : panel;
    Surface s;
    if (!s.ensure(appearance ? editor::u(editor::width) : px(W),
                  appearance ? editor::u(editor::height) : px(H)))
        return false;
    ShowWindow(host, SW_SHOWNOACTIVATE);
    RedrawWindow(host, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    if (appearance)
        editor::draw(s.dc);
    else
        drawPanel(s.dc);
    for (HWND h = GetWindow(host, GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT)) {
        RECT r;
        GetWindowRect(h, &r);
        MapWindowPoints(HWND_DESKTOP, host, (POINT*)&r, 2);
        int id = SaveDC(s.dc);
        SetViewportOrgEx(s.dc, r.left, r.top, nullptr);
        SendMessageW(h, WM_PRINT, (WPARAM)s.dc, PRF_CLIENT | PRF_CHILDREN | PRF_NONCLIENT | PRF_ERASEBKGND);
        RestoreDC(s.dc, id);
        HDC live = GetDC(h);
        BitBlt(s.dc, r.left, r.top, r.right - r.left, r.bottom - r.top, live, 0, 0, SRCCOPY);
        ReleaseDC(h, live);
    }
    GdiFlush();
    BITMAPFILEHEADER file = {};
    BITMAPINFOHEADER bi = {};
    bi.biSize = sizeof(bi);
    bi.biWidth = s.width;
    bi.biHeight = -s.height;
    bi.biPlanes = 1;
    bi.biBitCount = 32;
    bi.biSizeImage = s.width * s.height * 4;
    file.bfType = 0x4d42;
    file.bfOffBits = sizeof(file) + sizeof(bi);
    file.bfSize = file.bfOffBits + bi.biSizeImage;
    FILE* fp = _wfopen(name, L"wb");
    if (!fp)
        return false;
    fwrite(&file, 1, sizeof(file), fp);
    fwrite(&bi, 1, sizeof(bi), fp);
    fwrite(s.data, bi.biSizeImage, 1, fp);
    fclose(fp);
    return true;
}
int WINAPI wWinMain(HINSTANCE app, HINSTANCE, LPWSTR, int) {
    checkLaunchModes();
    inst = app;
    testing = true;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX cc = {sizeof(cc), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&cc);
    GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (GdiplusStartup(&token, &input, nullptr) != Ok || !paths() || !loadAtlas() || !makeWindows())
        return 1;
    RAWKEYBOARD key = {};
    key.Message = WM_KEYDOWN;
    for (int v : {int('A'), int('0'), VK_OEM_1, VK_SPACE, VK_RETURN, VK_BACK, VK_DELETE, VK_PROCESSKEY}) {
        key.VKey = v;
        assert(typingKey(key, false));
        assert(!typingKey(key, true));
        key.Flags = RI_KEY_BREAK;
        assert(!typingKey(key, false));
        key.Flags = 0;
    }
    for (int v : {VK_MENU, VK_CONTROL, VK_LWIN, VK_SHIFT, VK_VOLUME_UP, VK_F5, VK_LEFT, VK_ESCAPE}) {
        key.VKey = v;
        assert(!typingKey(key, false));
    }
    assert(hideWhileTyping && control(HideWhileTyping));
    presence.typed(220, 240);
    SendMessageW(control(HideWhileTyping), BM_CLICK, 0, 0);
    assert(!hideWhileTyping && !presence.typing);
    SendMessageW(control(HideWhileTyping), BM_CLICK, 0, 0);
    assert(hideWhileTyping);
    cat.reset(300, 250, 40.5, true);
    RECT display = {0, 0, 1200, 800};
    for (int alpha : {0, 128, 255}) {
        if (!paintCat(40.5, display, alpha) || previousAlpha != alpha)
            return 24;
        visible = true; // exercise same-frame opacity changes
    }
    hideCat();
    hotkey = true;
    language = 2;
    translate();
    if (!snapshot(L"tmp\\panel-en.bmp"))
        return 2;
    language = 1;
    coat = 1;
    translate();
    if (!snapshot(L"tmp\\panel-zh.bmp"))
        return 3;
    command(AppearanceButton);
    if (!editor::window || !editor::widget(editor::sliderId + 5))
        return 11;
    auto click = [](int id) { SendMessageW(editor::widget(id), BM_CLICK, 0, 0); };
    auto select = [](int id, int value) {
        HWND c = editor::widget(id);
        SendMessageW(c, CB_SETCURSEL, value, 0);
        SendMessageW(editor::window, WM_COMMAND, MAKEWPARAM(id, CBN_SELCHANGE), (LPARAM)c);
    };
    auto slide = [](int index, int value) {
        HWND h = editor::widget(editor::sliderId + index);
        SendMessageW(h, TBM_SETPOS, TRUE, value);
        SendMessageW(editor::window, WM_HSCROLL, TB_ENDTRACK, (LPARAM)h);
    };
    select(editor::patternId, 2);
    click(editor::colorId + 7);
    click(editor::colorId + 14 + 2);
    click(editor::colorId + 28 + 2);
    click(editor::colorId + 35 + 1);
    slide(0, 133);
    slide(1, 123);
    slide(2, 119);
    slide(3, 118);
    slide(4, 105);
    slide(5, 115);
    if (style.size != 133 || style.look[1].shape[2] != 118 || style.look[1].pattern != 2 ||
        style.look[1].rgb[2] != 0x59b7ff || style.dot != 0x3d8bff || style.rim != 0xffffff || style.autoRim)
        return 12;
    if (!snapshot(L"tmp\\editor-zh.bmp", true))
        return 13;
    auto orange = style.look[1];
    select(editor::coatId, 0);
    click(editor::colorId + 1);
    select(editor::patternId, 1);
    click(editor::colorId + 7 + 1);
    if (!(style.look[1] == orange) || style.look[0].pattern != 1)
        return 14;
    language = 2;
    translate();
    SendMessageW(editor::window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(110, 170));
    SendMessageW(editor::window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(76, 170));
    SendMessageW(editor::window, WM_LBUTTONUP, 0, MAKELPARAM(76, 170));
    if (editor::rotation == 135)
        return 15;
    if (!snapshot(L"tmp\\editor-en.bmp", true))
        return 16;
    SendMessageW(editor::window, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(112, 170));
    if (editor::rotation != 135)
        return 17;
    click(editor::resetId);
    if (!(style.look[0] == model::Look::preset(0)) || !(style.look[1] == orange))
        return 18;
    select(editor::coatId, 1);
    language = 1;
    translate();
    click(editor::doneId);
    if (IsWindowVisible(editor::window))
        return 19;
    command(YarnButton);
    if (!yarnEnabled || !toy::drawWindow())
        return 20;
    auto center = toy::ball.center;
    toy::ball.grab(center);
    for (int i = 1; i <= 9; i++) {
        toy::ball.step(.016);
        toy::ball.drag(center + wool::Point{6. * i, 3. * i});
    }
    toy::release();
    if (toy::ball.held || !toy::ball.active())
        return 21;
    for (int i = 0; i < 700; i++)
        toy::ball.step(.016);
    if (toy::ball.active())
        return 22;
    command(RecallYarn);
    if (!toy::drawWindow())
        return 23;
    // Feed the real handle a quick tap and let the wool settle without posting global events.
    SendMessageW(toy::grip, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 5));
    if (!toy::ball.held)
        return 25;
    SendMessageW(toy::grip, WM_LBUTTONUP, 0, MAKELPARAM(5, 5));
    if (toy::ball.held || toy::ball.batAt < 0)
        return 26;
    for (int i = 0; i < 13; i++)
        toy::ball.step(.016);
    if (toy::ball.velocity.norm() < 50)
        return 27;
    toy::ball.setBounds({0, 0}, {1200, 800}, 3);
    toy::ball.place({500, 500});
    if (!toy::drawWindow())
        return 28;
    CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
    Bitmap yarnPreview(toy::canvas.width, toy::canvas.height, toy::canvas.width * 4, PixelFormat32bppPARGB,
                       (BYTE*)toy::canvas.data);
    if (yarnPreview.Save(L"tmp\\yarn.png", &png, nullptr) != Ok)
        return 29;
    for (int k = 0; k < 16; k++) {
        auto& m = motions[k];
        auto b = picture(PER_COAT + m.offset + m.count / 2);
        if (!b || b->GetWidth() < 25)
            return 30;
    }
    // Never use a real user's startup folder during this test.
    if (!GetFullPathNameW(L"tmp\\demo.lnk", MAX_PATH, shortcut, nullptr))
        return 4;
    if (!startup(true) || !starts())
        return 5;
    if (!startup(false) || starts())
        return 6;
    if (!GetFullPathNameW(L"tmp\\demo.ini", MAX_PATH, ini, nullptr))
        return 7;
    testing = false;
    save();
    testing = true;
    language = 2;
    coat = 0;
    style = Appearance();
    yarnEnabled = false;
    load();
    if (!yarnEnabled || !(style.look[1] == orange) || style.size != 133 || style.rim != 0xffffff ||
        style.autoRim)
        return 24;
    if (language != 1 || coat != 1 || !zh)
        return 8;
    command(Pause);
    if (!paused || visible)
        return 9;
    command(Pause);
    if (paused)
        return 10;
    DestroyWindow(panel);
    return 0;
}
