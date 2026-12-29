#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <shellapi.h>

enum { ID_ICON = 1, TRAY_MESSAGE = WM_APP + 1, ID_LEFT = 1, ID_RIGHT,
       ID_EXIT, ID_TIMER, SHAKE_PIXELS = 8, SHAKE_MS = 450, CLICK_MS = 500 };
static const wchar_t class_name[] = L"MouseTool.Tray.39FC166D";
static NOTIFYICONDATAW icon;
static UINT taskbar_created;
static int mode;
static wchar_t tip[100];

static const wchar_t *bind_key(HWND window, int id, UINT key) {
    if (RegisterHotKey(window, id, MOD_ALT | MOD_NOREPEAT, key))
        return id == ID_LEFT ? L"Alt+2" : L"Alt+3";
    if (RegisterHotKey(window, id, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, key))
        return id == ID_LEFT ? L"Ctrl+Alt+2" : L"Ctrl+Alt+3";
    return NULL;
}

static void show_help(HWND window) {
    ShowWindow(window, SW_RESTORE);
    SetForegroundWindow(window);
}
static ULONGLONG next_click;
typedef struct { POINT point; ULONGLONG time; } Sample;
static Sample samples[40];
static unsigned sample_count, write_index;

static BOOL add_icon(void) {
    return Shell_NotifyIconW(NIM_ADD, &icon);
}

static void set_mode(HWND window, int new_mode) {
    KillTimer(window, ID_TIMER);
    mode = new_mode;
    sample_count = write_index = 0;
    next_click = 0;
    if (mode && !SetTimer(window, ID_TIMER, 15, NULL)) {
        mode = 0;
        MessageBoxW(NULL, L"无法启动连点计时器，请重试。", L"鼠标连点", MB_ICONERROR);
    }
    lstrcpynW(icon.szTip, mode == ID_LEFT ? L"左键连点中 · 轻晃鼠标停止" :
                          mode == ID_RIGHT ? L"右键连点中 · 轻晃鼠标停止" :
                          tip, ARRAYSIZE(icon.szTip));
    Shell_NotifyIconW(NIM_MODIFY, &icon);
}

// Look for a short outward movement and a return on the same axis.
static BOOL shook_mouse(POINT now, ULONGLONG time) {
    LONG min_x = now.x, max_x = now.x, min_y = now.y, max_y = now.y;
    unsigned capacity = ARRAYSIZE(samples);
    for (unsigned i = 0; i < sample_count; ++i) {
        Sample prior = samples[(write_index + capacity - 1 - i) % capacity];
        if (time - prior.time > SHAKE_MS) break;
        if ((max_x - now.x >= SHAKE_PIXELS && max_x - prior.point.x >= SHAKE_PIXELS) ||
            (now.x - min_x >= SHAKE_PIXELS && prior.point.x - min_x >= SHAKE_PIXELS) ||
            (max_y - now.y >= SHAKE_PIXELS && max_y - prior.point.y >= SHAKE_PIXELS) ||
            (now.y - min_y >= SHAKE_PIXELS && prior.point.y - min_y >= SHAKE_PIXELS))
            return TRUE;
        min_x = min(min_x, prior.point.x);
        max_x = max(max_x, prior.point.x);
        min_y = min(min_y, prior.point.y);
        max_y = max(max_y, prior.point.y);
    }
    samples[write_index] = (Sample){now, time};
    write_index = (write_index + 1) % capacity;
    if (sample_count < capacity) ++sample_count;
    return FALSE;
}

static BOOL click_mouse(int button) {
    INPUT pair[2] = {0};
    pair[0].type = pair[1].type = INPUT_MOUSE;
    pair[0].mi.dwFlags = button == ID_LEFT ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_RIGHTDOWN;
    pair[1].mi.dwFlags = button == ID_LEFT ? MOUSEEVENTF_LEFTUP : MOUSEEVENTF_RIGHTUP;
    UINT sent = SendInput(2, pair, sizeof(INPUT));
    if (sent == 1) SendInput(1, &pair[1], sizeof(INPUT));
    return sent == 2;
}

static void timer_tick(HWND window) {
    POINT cursor;
    ULONGLONG now = GetTickCount64();
    if (!mode) return;
    if (!GetCursorPos(&cursor) || shook_mouse(cursor, now)) {
        set_mode(window, 0);
        return;
    }
    if ((GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_CONTROL)) & 0x8000) { next_click = 0; return; }
    if (now < next_click) return;
    if (!click_mouse(mode)) {
        set_mode(window, 0);
        return;
    }
    next_click = now - next_click >= CLICK_MS ? now + CLICK_MS : next_click + CLICK_MS;
}

static void tray_menu(HWND window) {
    POINT cursor;
    HMENU menu = CreatePopupMenu();
    set_mode(window, 0);
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, ID_EXIT, L"退出");
    GetCursorPos(&cursor);
    SetForegroundWindow(window);
    UINT result = TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
                                 cursor.x, cursor.y, 0, window, NULL);
    DestroyMenu(menu);
    if (result == ID_EXIT) DestroyWindow(window);
    else PostMessageW(window, WM_NULL, 0, 0);
}

static LRESULT CALLBACK handle_message(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == taskbar_created && taskbar_created) { add_icon(); return 0; }
    switch (msg) {
        case WM_CLOSE:
            ShowWindow(window, SW_HIDE);
            return 0;
        case WM_APP + 2:
            show_help(window);
            return 0;
        case WM_HOTKEY:
            ShowWindow(window, SW_HIDE);
            if (wp == ID_LEFT || wp == ID_RIGHT) set_mode(window, mode == (int)wp ? 0 : (int)wp);
            return 0;
        case WM_TIMER:
            if (wp == ID_TIMER) timer_tick(window);
            return 0;
        case TRAY_MESSAGE:
            if (lp == WM_LBUTTONUP) show_help(window);
            if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) tray_menu(window);
            return 0;
        case WM_DESTROY:
            KillTimer(window, ID_TIMER);
            UnregisterHotKey(window, ID_LEFT);
            UnregisterHotKey(window, ID_RIGHT);
            Shell_NotifyIconW(NIM_DELETE, &icon);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show) {
    (void)previous; (void)args; (void)show;
    HANDLE lock = CreateMutexW(NULL, FALSE, L"Local\\MouseTool.Tray.39FC166D");
    if (!lock) {
        MessageBoxW(NULL, L"无法创建程序锁。", L"鼠标连点", MB_ICONERROR);
        return 1;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowW(class_name, NULL);
        if (other) {
            DWORD pid;
            GetWindowThreadProcessId(other, &pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(other, WM_APP + 2, 0, 0);
        }
        CloseHandle(lock);
        return 0;
    }
    // Let Windows scale the fixed-size help window for high DPI.
    WNDCLASSW wc = {0};
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.lpfnWndProc = handle_message;
    wc.hInstance = instance;
    wc.lpszClassName = class_name;
    if (!RegisterClassW(&wc)) return 1;
    HWND window = CreateWindowW(class_name, L"鼠标连点", WS_CAPTION | WS_SYSMENU,
                                CW_USEDEFAULT, CW_USEDEFAULT, 480, 230,
                                NULL, NULL, instance, NULL);
    if (!window) return 1;
    icon.cbSize = sizeof(icon);
    icon.hWnd = window;
    icon.uID = ID_ICON;
    icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    icon.uCallbackMessage = TRAY_MESSAGE;
    icon.hIcon = LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                            GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);

    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    const wchar_t *error = NULL;
    const wchar_t *left = bind_key(window, ID_LEFT, '2');
    const wchar_t *right = bind_key(window, ID_RIGHT, '3');
    if (!left || !right) {
        error = !left ? L"左键快捷键 Alt+2 和 Ctrl+Alt+2 均不可用，请关闭占用快捷键的软件后重试。"
                      : L"右键快捷键 Alt+3 和 Ctrl+Alt+3 均不可用，请关闭占用快捷键的软件后重试。";
    } else {
        wsprintfW(tip, L"鼠标连点 · %s 左键 / %s 右键", left, right);
        lstrcpyW(icon.szTip, tip);
        wchar_t help[256];
        wsprintfW(help, L"左键连点    %s    /    右键连点    %s\r\n\r\n"
                        L"每 0.5 秒点击一次，再按同一快捷键或轻晃鼠标停止。\r\n\r\n"
                        L"关闭此窗口后仍在后台运行。双击程序可再看说明。\r\n"
                        L"右键点击任务栏托盘图标，选择“退出”可彻底关闭。", left, right);
        HWND label = CreateWindowW(L"STATIC", help, WS_CHILD | WS_VISIBLE,
                                    20, 18, 430, 165, window, NULL, instance, NULL);
        if (!label) error = L"无法显示快捷键说明。";
        else if (!add_icon()) error = L"无法添加托盘图标，请在任务栏可用后重试。";
        else SendMessageW(label, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    }
    if (error) {
        MessageBoxW(NULL, error, L"鼠标连点", MB_ICONERROR | MB_SETFOREGROUND);
        DestroyWindow(window);
        return 1;
    }
    show_help(window);
    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    CloseHandle(lock);
    return 0;
}
