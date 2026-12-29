#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <shellapi.h>

enum { ID_ICON = 1, TRAY_MESSAGE = WM_APP + 1, ID_LEFT = 1, ID_RIGHT,
       ID_EXIT, ID_TIMER, SHAKE_PIXELS = 8, SHAKE_MS = 450, ID_SAVE = 10, ID_RESET, ID_STATUS, ROW = 20 };
static const wchar_t class_name[] = L"MouseTool.Tray.39FC166D";
static NOTIFYICONDATAW icon;
static UINT taskbar_created;
static int mode;
static wchar_t tip[100];

typedef struct { UINT mods, key, ms; } Binding;
typedef struct { Binding button[2]; } Settings;
static const Settings defaults = {{{MOD_ALT, '2', 500}, {MOD_ALT, '3', 500}}};
static Settings active;
static BOOL registered;
static HFONT font;
static const wchar_t path[] = L"Software\\xyfergus\\mouseTool";
static const wchar_t *mod_names[] = {
    L"无", L"Alt", L"Ctrl", L"Ctrl+Alt", L"Shift", L"Alt+Shift", L"Ctrl+Shift", L"Ctrl+Alt+Shift"
};
enum { KEY_COUNT = 10 + 26 + 11 };

static UINT key_code(unsigned index) {
    if (index < 10) return '0' + index;
    if (index < 36) return 'A' + index - 10;
    if (index < KEY_COUNT) return VK_F1 + index - 36;
    return 0;
}

static void key_label(UINT key, wchar_t *label) {
    if (key >= VK_F1) wsprintfW(label, L"F%u", key - VK_F1 + 1);
    else wsprintfW(label, L"%c", key);
}

static BOOL valid(Binding b) {
    if (b.mods >= ARRAYSIZE(mod_names) || b.ms < 20 || b.ms > 60000) return FALSE;
    if (b.key >= VK_F1 && b.key <= VK_F11) return TRUE;
    return (b.mods & (MOD_ALT | MOD_CONTROL)) &&
           ((b.key >= '0' && b.key <= '9') || (b.key >= 'A' && b.key <= 'Z'));
}

static BOOL same_key(Settings s) {
    return s.button[0].mods == s.button[1].mods && s.button[0].key == s.button[1].key;
}

static BOOL load_settings(Settings *s) {
    DWORD size = sizeof(*s);
    return RegGetValueW(HKEY_CURRENT_USER, path, L"Settings", RRF_RT_REG_BINARY,
                        NULL, s, &size) == ERROR_SUCCESS && size == sizeof(*s) &&
           valid(s->button[0]) && valid(s->button[1]) && !same_key(*s);
}

static void unbind(HWND w) {
    UnregisterHotKey(w, ID_LEFT);
    UnregisterHotKey(w, ID_RIGHT);
    registered = FALSE;
}

static BOOL bind_settings(HWND w, Settings s, BOOL fallback) {
    wchar_t names[2][32];
    for (int i = 0; i < 2; ++i) {
        Binding *b = &s.button[i];
        if (!RegisterHotKey(w, ID_LEFT+i, b->mods | MOD_NOREPEAT, b->key)) {
            b->mods |= MOD_CONTROL;
            if (!fallback || !RegisterHotKey(w, ID_LEFT+i, b->mods | MOD_NOREPEAT, b->key)) {
                unbind(w);
                return FALSE;
            }
        }
        wchar_t key[8];
        key_label(b->key, key);
        wsprintfW(names[i], L"%s%s%s", b->mods ? mod_names[b->mods] : L"", b->mods ? L"+" : L"", key);
    }
    active = s;
    registered = TRUE;
    wsprintfW(tip, L"左键 %s · %u ms   /   右键 %s · %u ms",
              names[0], s.button[0].ms, names[1], s.button[1].ms);
    return TRUE;
}

static void set_mode(HWND window, int new_mode);
static void fill_fields(HWND w, Settings s) {
    for (int i = 0; i < 2; ++i) {
        int id = ROW + i*3;
        Binding b = s.button[i];
        SendDlgItemMessageW(w, id, CB_SETCURSEL, b.mods, 0);
        for (unsigned k = 0; k < KEY_COUNT; ++k)
            if (key_code(k) == b.key) SendDlgItemMessageW(w, id+1, CB_SETCURSEL, k, 0);
        SetDlgItemInt(w, id+2, b.ms, FALSE);
    }
}

static void save_settings(HWND w) {
    Settings next;
    for (int i = 0; i < 2; ++i) {
        int id = ROW + i*3;
        UINT k = SendDlgItemMessageW(w, id+1, CB_GETCURSEL, 0, 0);
        UINT mods = SendDlgItemMessageW(w, id, CB_GETCURSEL, 0, 0);
        wchar_t input[16];
        GetDlgItemTextW(w, id+2, input, ARRAYSIZE(input));
        UINT ms = GetDlgItemInt(w, id+2, NULL, FALSE);
        for (int j = 0; input[j]; ++j)
            if (input[j] < L'0' || input[j] > L'9') ms = 0;
        if (ms < 20 || ms > 60000) {
            SetDlgItemTextW(w, ID_STATUS, L"间隔请输入 20 到 60000 之间的整数（毫秒）。");
            SetFocus(GetDlgItem(w, id+2));
            return;
        }
        next.button[i] = (Binding){mods, key_code(k), ms};
        if (!valid(next.button[i])) {
            SetDlgItemTextW(w, ID_STATUS, L"字母和数字请搭配 Ctrl 或 Alt。F1–F11 可以单独使用。");
            return;
        }
    }
    if (same_key(next)) {
        SetDlgItemTextW(w, ID_STATUS, L"左右键不能使用相同的快捷键。");
        return;
    }
    Settings old = active;
    BOOL had_keys = registered;
    unbind(w);
    const wchar_t *error = NULL;
    if (!bind_settings(w, next, FALSE))
        error = L"快捷键已被占用，请换一组。原设置仍有效。";
    else if (RegSetKeyValueW(HKEY_CURRENT_USER, path, L"Settings", REG_BINARY,
                             &next, sizeof(next)) != ERROR_SUCCESS)
        error = L"无法保存到当前用户的注册表。原设置仍有效。";
    if (error) {
        unbind(w);
        if (!had_keys || !bind_settings(w, old, FALSE)) {
            active = old;
            lstrcpyW(tip, L"鼠标连点 · 快捷键未启用");
            error = L"保存失败，快捷键未启用。请更换组合并重新保存。";
        }
    }
    set_mode(w, 0);
    SetDlgItemTextW(w, ID_STATUS, error ? error : L"已保存并生效。关闭窗口后仍可使用快捷键。");
}

static HWND control(HWND w, const wchar_t *cls, const wchar_t *text, DWORD style,
                    int id, int x, int y, int width, int height) {
    HWND c = CreateWindowW(cls, text, WS_CHILD | WS_VISIBLE | style, x,y,width,height,
                           w, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (c) SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
    return c;
}

static BOOL create_fields(HWND w) {
    font = CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,
                       CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
    control(w,L"STATIC",L"组合键",0,0,100,20,150,24);
    control(w,L"STATIC",L"按键",0,0,262,20,78,24);
    control(w,L"STATIC",L"间隔（毫秒）",0,0,358,20,120,24);
    for (int i = 0; i < 2; ++i) {
        int y = 52 + i*44, id = ROW + i*3;
        DWORD combo = WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL;
        control(w,L"STATIC",i ? L"右键" : L"左键",0,0,24,y+3,70,24);
        HWND mods = control(w,L"COMBOBOX",L"",combo,id,100,y,150,260);
        HWND key = control(w,L"COMBOBOX",L"",combo,id+1,262,y,82,300);
        HWND ms = control(w,L"EDIT",L"",WS_TABSTOP|WS_BORDER|ES_NUMBER|ES_CENTER,id+2,358,y,112,26);
        if (!mods || !key || !ms) return FALSE;
        SendMessageW(ms, EM_SETLIMITTEXT, 9, 0);
        for (unsigned j = 0; j < ARRAYSIZE(mod_names); ++j)
            SendMessageW(mods, CB_ADDSTRING, 0, (LPARAM)mod_names[j]);
        for (unsigned j = 0; j < KEY_COUNT; ++j) {
            wchar_t label[8];
            key_label(key_code(j), label);
            SendMessageW(key, CB_ADDSTRING, 0, (LPARAM)label);
        }
    }
    control(w,L"STATIC",L"间隔范围 20–60000 毫秒，1000 毫秒为 1 秒。\r\n再按同一快捷键或轻晃鼠标停止，单击托盘图标打开设置。",
            0,0,24,144,454,55);
    control(w,L"STATIC",L"",0,ID_STATUS,24,206,454,44);
    return control(w,L"BUTTON",L"恢复默认",WS_TABSTOP,ID_RESET,24,254,110,34) &&
           control(w,L"BUTTON",L"保存并应用",WS_TABSTOP|BS_DEFPUSHBUTTON,ID_SAVE,336,254,134,34);
}

static void show_settings(HWND window) {
    set_mode(window, 0);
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
    if ((GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_SHIFT)) & 0x8000) { next_click = 0; return; }
    if (now < next_click) return;
    if (!click_mouse(mode)) {
        set_mode(window, 0);
        return;
    }
    UINT interval = active.button[mode - ID_LEFT].ms;
    next_click = now - next_click >= interval ? now + interval : next_click + interval;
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
        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case ID_SAVE:
                case IDOK:
                    save_settings(window);
                    return 0;
                case ID_RESET:
                    fill_fields(window, defaults);
                    SetDlgItemTextW(window, ID_STATUS, L"点击“保存并应用”后恢复默认设置。");
                    return 0;
                case IDCANCEL:
                    PostMessageW(window, WM_CLOSE, 0, 0);
                    return 0;
            }
            if (LOWORD(wp) >= ROW && (HIWORD(wp) == EN_CHANGE || HIWORD(wp) == CBN_SELCHANGE))
                SetDlgItemTextW(window, ID_STATUS, L"修改尚未保存。");
            return 0;
        case WM_CLOSE:
            fill_fields(window, active);
            SetDlgItemTextW(window, ID_STATUS, tip);
            ShowWindow(window, SW_HIDE);
            return 0;
        case WM_APP + 2:
            show_settings(window);
            return 0;
        case WM_HOTKEY:
            if (!registered || (wp != ID_LEFT && wp != ID_RIGHT)) return 0;
            if (IsWindowVisible(window)) {
                fill_fields(window, active);
                SetDlgItemTextW(window, ID_STATUS, tip);
            }
            ShowWindow(window, SW_HIDE);
            set_mode(window, mode == (int)wp ? 0 : (int)wp);
            return 0;
        case WM_TIMER:
            if (wp == ID_TIMER) timer_tick(window);
            return 0;
        case TRAY_MESSAGE:
            if (lp == WM_LBUTTONUP) show_settings(window);
            if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) tray_menu(window);
            return 0;
        case WM_DESTROY:
            KillTimer(window, ID_TIMER);
            unbind(window);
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
    // Let Windows scale the fixed-size settings window for high DPI.
    WNDCLASSW wc = {0};
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.lpfnWndProc = handle_message;
    wc.hInstance = instance;
    wc.lpszClassName = class_name;
    if (!RegisterClassW(&wc)) return 1;
    RECT rect = {0,0,496,310};
    AdjustWindowRect(&rect, WS_CAPTION | WS_SYSMENU, FALSE);
    HWND window = CreateWindowW(class_name, L"鼠标连点 · 设置", WS_CAPTION | WS_SYSMENU,
                                CW_USEDEFAULT, CW_USEDEFAULT, rect.right-rect.left, rect.bottom-rect.top,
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
    if (!create_fields(window) || !add_icon()) {
        MessageBoxW(NULL, L"无法创建设置窗口或托盘图标。", L"鼠标连点", MB_ICONERROR);
        DestroyWindow(window);
        return 1;
    }
    BOOL loaded = load_settings(&active);
    if (!loaded) active = defaults;
    if (!bind_settings(window, active, !loaded))
        lstrcpyW(tip, L"快捷键被占用，连点未启用。请更换快捷键并保存。");
    fill_fields(window, active);
    SetDlgItemTextW(window, ID_STATUS, tip);
    show_settings(window);
    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0) {
        if (IsWindowVisible(window) && IsDialogMessageW(window, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    DeleteObject(font);
    CloseHandle(lock);
    return 0;
}
