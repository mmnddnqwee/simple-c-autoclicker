#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <commctrl.h>
#include <fstream>
#include <string>
#include <thread>
#include <atomic>
#include <chrono>
#include <direct.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "kernel32.lib")

#pragma comment(linker,"\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

using namespace std;

atomic<bool> g_clicking(false);
atomic<bool> g_exit(false);
atomic<bool> g_emergencyStop(false);
HANDLE g_hClickThread = NULL;
HANDLE g_hHotkeyThread = NULL;

struct Settings {
    int clickKey1 = VK_XBUTTON1;
    int clickKey2 = VK_XBUTTON2;
    int clickKey3 = 0;
    int toggleKey = VK_F6;
    int emergencyKey = VK_F12;
    bool holdMode = false;
    int clickDelay = 10;
    int mouseButton = 0;
    bool enabled = true;
    int* bindingTarget = nullptr;
} settings;

const wstring CONFIG_PATH = L"C:/autoclicker/";
const wstring CONFIG_FILE = CONFIG_PATH + L"settings.ini";

#define ID_BTN_KEY1       1001
#define ID_BTN_KEY2       1002
#define ID_BTN_KEY3       1003
#define ID_BTN_TOGGLE     1004
#define ID_BTN_EMERGENCY  1014
#define ID_CHK_HOLD       1005
#define ID_EDIT_DELAY     1006
#define ID_COMBO_BUTTON   1007
#define ID_CHK_ENABLED    1008
#define ID_BTN_SAVE       1009
#define ID_BTN_DEFAULT    1010
#define ID_BTN_APPLY      1011
#define ID_BTN_CLEAR1     1015
#define ID_BTN_CLEAR2     1016
#define ID_BTN_CLEAR3     1017
#define ID_BTN_CLEAR_TOGGLE 1018
#define ID_BTN_CLEAR_EMERGENCY 1019
#define ID_STAT_STATUS    1012
#define ID_TIMER          1013

HWND g_hWnd = NULL;
HWND g_hStatus = NULL;
HINSTANCE g_hInst = NULL;
HWND g_hBtnKey1 = NULL, g_hBtnKey2 = NULL, g_hBtnKey3 = NULL;
HWND g_hBtnToggle = NULL, g_hBtnEmergency = NULL;
HWND g_hChkHold = NULL, g_hChkEnabled = NULL;
HWND g_hEditDelay = NULL;
HWND g_hComboButton = NULL;
bool g_isBinding = false;
int* g_bindingTarget = nullptr;
HHOOK g_hKeyboardHook = NULL;
HHOOK g_hMouseHook = NULL;

string WideToUtf8(const wstring& wstr) {
    if (wstr.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.length(), NULL, 0, NULL, NULL);
    string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.length(), &result[0], size, NULL, NULL);
    return result;
}

wstring Utf8ToWide(const string& str) {
    if (str.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.length(), NULL, 0);
    wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.length(), &result[0], size);
    return result;
}

wstring GetKeyName(int vkCode) {
    if (vkCode == 0) return L"None";
    if (vkCode >= 'A' && vkCode <= 'Z') {
        wchar_t key[] = { (wchar_t)vkCode, 0 };
        return wstring(key);
    }
    if (vkCode >= '0' && vkCode <= '9') {
        wchar_t key[] = { (wchar_t)vkCode, 0 };
        return wstring(key);
    }
    
    switch (vkCode) {
        case VK_LBUTTON: return L"Mouse Left";
        case VK_RBUTTON: return L"Mouse Right";
        case VK_MBUTTON: return L"Mouse Middle";
        case VK_XBUTTON1: return L"Mouse X1";
        case VK_XBUTTON2: return L"Mouse X2";
        case VK_F1: return L"F1";
        case VK_F2: return L"F2";
        case VK_F3: return L"F3";
        case VK_F4: return L"F4";
        case VK_F5: return L"F5";
        case VK_F6: return L"F6";
        case VK_F7: return L"F7";
        case VK_F8: return L"F8";
        case VK_F9: return L"F9";
        case VK_F10: return L"F10";
        case VK_F11: return L"F11";
        case VK_F12: return L"F12";
        case VK_SPACE: return L"Space";
        case VK_RETURN: return L"Enter";
        case VK_ESCAPE: return L"Esc";
        case VK_TAB: return L"Tab";
        case VK_SHIFT: return L"Shift";
        case VK_CONTROL: return L"Ctrl";
        case VK_MENU: return L"Alt";
        case VK_HOME: return L"Home";
        case VK_END: return L"End";
        case VK_PRIOR: return L"Page Up";
        case VK_NEXT: return L"Page Down";
        case VK_INSERT: return L"Insert";
        case VK_DELETE: return L"Delete";
        default: {
            wchar_t buf[32];
            swprintf_s(buf, 32, L"Key%d", vkCode);
            return wstring(buf);
        }
    }
}

void CreateConfigDirectory() {
    _wmkdir(CONFIG_PATH.c_str());
}

void SaveSettings() {
    CreateConfigDirectory();
    string utf8Path = WideToUtf8(CONFIG_FILE);
    ofstream file(utf8Path);
    if (file.is_open()) {
        file << "[AutoClicker]\n";
        file << "ClickKey1=" << settings.clickKey1 << "\n";
        file << "ClickKey2=" << settings.clickKey2 << "\n";
        file << "ClickKey3=" << settings.clickKey3 << "\n";
        file << "ToggleKey=" << settings.toggleKey << "\n";
        file << "EmergencyKey=" << settings.emergencyKey << "\n";
        file << "HoldMode=" << (settings.holdMode ? 1 : 0) << "\n";
        file << "ClickDelay=" << settings.clickDelay << "\n";
        file << "MouseButton=" << settings.mouseButton << "\n";
        file << "Enabled=" << (settings.enabled ? 1 : 0) << "\n";
        file.close();
    }
}

void LoadSettings() {
    string utf8Path = WideToUtf8(CONFIG_FILE);
    ifstream file(utf8Path);
    if (file.is_open()) {
        string line;
        while (getline(file, line)) {
            if (line.find("ClickKey1=") == 0)
                settings.clickKey1 = stoi(line.substr(10));
            else if (line.find("ClickKey2=") == 0)
                settings.clickKey2 = stoi(line.substr(10));
            else if (line.find("ClickKey3=") == 0)
                settings.clickKey3 = stoi(line.substr(10));
            else if (line.find("ToggleKey=") == 0)
                settings.toggleKey = stoi(line.substr(10));
            else if (line.find("EmergencyKey=") == 0)
                settings.emergencyKey = stoi(line.substr(13));
            else if (line.find("HoldMode=") == 0)
                settings.holdMode = stoi(line.substr(9)) == 1;
            else if (line.find("ClickDelay=") == 0)
                settings.clickDelay = stoi(line.substr(11));
            else if (line.find("MouseButton=") == 0)
                settings.mouseButton = stoi(line.substr(12));
            else if (line.find("Enabled=") == 0)
                settings.enabled = stoi(line.substr(8)) == 1;
        }
        file.close();
    }
    
    if (settings.clickDelay < 1) settings.clickDelay = 10;
    if (settings.clickDelay > 1000) settings.clickDelay = 100;
}

void ApplySettingsToUI() {
    SetWindowTextW(g_hBtnKey1, (L"Click 1: " + GetKeyName(settings.clickKey1)).c_str());
    SetWindowTextW(g_hBtnKey2, (L"Click 2: " + GetKeyName(settings.clickKey2)).c_str());
    SetWindowTextW(g_hBtnKey3, (L"Click 3: " + GetKeyName(settings.clickKey3)).c_str());
    SetWindowTextW(g_hBtnToggle, (L"Toggle: " + GetKeyName(settings.toggleKey)).c_str());
    SetWindowTextW(g_hBtnEmergency, (L"Emergency: " + GetKeyName(settings.emergencyKey)).c_str());
    
    SendMessageW(g_hChkHold, BM_SETCHECK, settings.holdMode ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_hChkEnabled, BM_SETCHECK, settings.enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    
    wchar_t delayStr[10];
    swprintf_s(delayStr, 10, L"%d", settings.clickDelay);
    SetWindowTextW(g_hEditDelay, delayStr);
    
    SendMessageW(g_hComboButton, CB_SETCURSEL, settings.mouseButton, 0);
}

void ApplySettingsFromUI() {
    wchar_t delayStr[10];
    GetWindowTextW(g_hEditDelay, delayStr, 10);
    settings.clickDelay = _wtoi(delayStr);
    if (settings.clickDelay < 1) settings.clickDelay = 1;
    if (settings.clickDelay > 1000) settings.clickDelay = 1000;
    
    settings.holdMode = (SendMessageW(g_hChkHold, BM_GETCHECK, 0, 0) == BST_CHECKED);
    settings.enabled = (SendMessageW(g_hChkEnabled, BM_GETCHECK, 0, 0) == BST_CHECKED);
    settings.mouseButton = SendMessageW(g_hComboButton, CB_GETCURSEL, 0, 0);
}

void ResetToDefaults() {
    settings.clickKey1 = VK_XBUTTON1;
    settings.clickKey2 = VK_XBUTTON2;
    settings.clickKey3 = 0;
    settings.toggleKey = VK_F6;
    settings.emergencyKey = VK_F12;
    settings.holdMode = false;
    settings.clickDelay = 10;
    settings.mouseButton = 0;
    settings.enabled = true;
    ApplySettingsToUI();
}

DWORD WINAPI ClickerThread(LPVOID param) {
    while (!g_exit) {
        if (g_clicking && settings.enabled && !g_emergencyStop) {
            DWORD dwFlags;
            switch (settings.mouseButton) {
                case 0: dwFlags = MOUSEEVENTF_LEFTDOWN | MOUSEEVENTF_LEFTUP; break;
                case 1: dwFlags = MOUSEEVENTF_RIGHTDOWN | MOUSEEVENTF_RIGHTUP; break;
                case 2: dwFlags = MOUSEEVENTF_MIDDLEDOWN | MOUSEEVENTF_MIDDLEUP; break;
                default: dwFlags = MOUSEEVENTF_LEFTDOWN | MOUSEEVENTF_LEFTUP;
            }
            
            INPUT input = {0};
            input.type = INPUT_MOUSE;
            input.mi.dwFlags = dwFlags;
            SendInput(1, &input, sizeof(INPUT));
            
            this_thread::sleep_for(chrono::milliseconds(settings.clickDelay));
        }
        this_thread::sleep_for(chrono::milliseconds(1));
    }
    return 0;
}

DWORD WINAPI HotkeyThread(LPVOID param) {
    bool lastState1 = false, lastState2 = false, lastState3 = false;
    bool lastEmergencyState = false;
    
    while (!g_exit) {
        if (settings.enabled && !g_emergencyStop) {
            bool state1 = (GetAsyncKeyState(settings.clickKey1) & 0x8000) != 0;
            bool state2 = (settings.clickKey2 && (GetAsyncKeyState(settings.clickKey2) & 0x8000)) != 0;
            bool state3 = (settings.clickKey3 && (GetAsyncKeyState(settings.clickKey3) & 0x8000)) != 0;
            
            if (settings.holdMode) {
                g_clicking = state1 || state2 || state3;
            } else {
                if (state1 && !lastState1) g_clicking = !g_clicking;
                if (settings.clickKey2 && state2 && !lastState2) g_clicking = !g_clicking;
                if (settings.clickKey3 && state3 && !lastState3) g_clicking = !g_clicking;
            }
            
            lastState1 = state1;
            lastState2 = state2;
            lastState3 = state3;
        }
        
        if (GetAsyncKeyState(settings.toggleKey) & 1) {
            if (!g_emergencyStop) {
                settings.enabled = !settings.enabled;
                if (!settings.enabled) g_clicking = false;
                SendMessageW(g_hChkEnabled, BM_SETCHECK, settings.enabled ? BST_CHECKED : BST_UNCHECKED, 0);
                Beep(500, 100);
            }
        }
        
        bool emergencyState = (GetAsyncKeyState(settings.emergencyKey) & 1) != 0;
        if (emergencyState && !lastEmergencyState) {
            g_emergencyStop = !g_emergencyStop;
            if (g_emergencyStop) {
                g_clicking = false;
                Beep(1000, 200);
                Beep(800, 200);
            } else {
                Beep(800, 200);
                Beep(1000, 200);
            }
        }
        lastEmergencyState = emergencyState;
        
        this_thread::sleep_for(chrono::milliseconds(10));
    }
    return 0;
}

void UpdateStatusBar() {
    wstring status = L"Status: ";
    if (g_emergencyStop) status += L"EMERGENCY STOP";
    else if (!settings.enabled) status += L"DISABLED";
    else if (g_clicking) status += L"ACTIVE";
    else status += L"READY";
    
    status += L" | Mode: " + wstring(settings.holdMode ? L"HOLD" : L"TOGGLE");
    status += L" | Delay: " + to_wstring(settings.clickDelay) + L" ms";
    
    SetWindowTextW(g_hStatus, status.c_str());
}

LRESULT CALLBACK BindingProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && g_isBinding && g_bindingTarget) {
        if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
            KBDLLHOOKSTRUCT* kbd = (KBDLLHOOKSTRUCT*)lParam;
            if (kbd->vkCode != VK_ESCAPE) {
                *g_bindingTarget = kbd->vkCode;
                g_isBinding = false;
                g_bindingTarget = nullptr;
                ApplySettingsToUI();
                Beep(800, 100);
            } else {
                g_isBinding = false;
                g_bindingTarget = nullptr;
                Beep(400, 100);
            }
            return 1;
        }
        if (wParam >= WM_MOUSEFIRST && wParam <= WM_MOUSELAST) {
            MSLLHOOKSTRUCT* mouse = (MSLLHOOKSTRUCT*)lParam;
            int vkCode = 0;
            switch (wParam) {
                case WM_LBUTTONDOWN: vkCode = VK_LBUTTON; break;
                case WM_RBUTTONDOWN: vkCode = VK_RBUTTON; break;
                case WM_MBUTTONDOWN: vkCode = VK_MBUTTON; break;
                case WM_XBUTTONDOWN: 
                    vkCode = (mouse->mouseData >> 16) == 1 ? VK_XBUTTON1 : VK_XBUTTON2;
                    break;
            }
            if (vkCode) {
                *g_bindingTarget = vkCode;
                g_isBinding = false;
                g_bindingTarget = nullptr;
                ApplySettingsToUI();
                Beep(800, 100);
                return 1;
            }
        }
    }
    return CallNextHookEx(NULL, code, wParam, lParam);
}

void StartBinding(int* target, const wchar_t* buttonName) {
    g_bindingTarget = target;
    g_isBinding = true;
    wstring msg = L"Press key for " + wstring(buttonName) + L"... (ESC to cancel)";
    SetWindowTextW(g_hStatus, msg.c_str());
}

void ClearBind(int* target) {
    *target = 0;
    ApplySettingsToUI();
    Beep(600, 50);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE: {
            int y = 20;
            int x = 20;
            
            g_hBtnKey1 = CreateWindowW(L"BUTTON", L"", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x, y, 320, 30, hWnd, (HMENU)ID_BTN_KEY1, g_hInst, NULL);
            CreateWindowW(L"BUTTON", L"Clear", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x + 325, y, 60, 30, hWnd, (HMENU)ID_BTN_CLEAR1, g_hInst, NULL);
            y += 40;
            
            g_hBtnKey2 = CreateWindowW(L"BUTTON", L"", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x, y, 320, 30, hWnd, (HMENU)ID_BTN_KEY2, g_hInst, NULL);
            CreateWindowW(L"BUTTON", L"Clear", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x + 325, y, 60, 30, hWnd, (HMENU)ID_BTN_CLEAR2, g_hInst, NULL);
            y += 40;
            
            g_hBtnKey3 = CreateWindowW(L"BUTTON", L"", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x, y, 320, 30, hWnd, (HMENU)ID_BTN_KEY3, g_hInst, NULL);
            CreateWindowW(L"BUTTON", L"Clear", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x + 325, y, 60, 30, hWnd, (HMENU)ID_BTN_CLEAR3, g_hInst, NULL);
            y += 40;
            
            g_hBtnToggle = CreateWindowW(L"BUTTON", L"", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x, y, 320, 30, hWnd, (HMENU)ID_BTN_TOGGLE, g_hInst, NULL);
            CreateWindowW(L"BUTTON", L"Clear", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x + 325, y, 60, 30, hWnd, (HMENU)ID_BTN_CLEAR_TOGGLE, g_hInst, NULL);
            y += 40;
            
            g_hBtnEmergency = CreateWindowW(L"BUTTON", L"", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x, y, 320, 30, hWnd, (HMENU)ID_BTN_EMERGENCY, g_hInst, NULL);
            CreateWindowW(L"BUTTON", L"Clear", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x + 325, y, 60, 30, hWnd, (HMENU)ID_BTN_CLEAR_EMERGENCY, g_hInst, NULL);
            y += 50;
            
            CreateWindowW(L"STATIC", L"Mode:", WS_VISIBLE | WS_CHILD,
                x, y, 50, 25, hWnd, NULL, g_hInst, NULL);
            g_hChkHold = CreateWindowW(L"BUTTON", L"Hold (click while key pressed)", 
                WS_VISIBLE | WS_CHILD | BS_AUTOCHECKBOX,
                x + 55, y, 280, 25, hWnd, (HMENU)ID_CHK_HOLD, g_hInst, NULL);
            y += 35;
            
            CreateWindowW(L"STATIC", L"Delay (ms):", WS_VISIBLE | WS_CHILD,
                x, y, 80, 25, hWnd, NULL, g_hInst, NULL);
            g_hEditDelay = CreateWindowW(L"EDIT", L"10", WS_VISIBLE | WS_CHILD | WS_BORDER | ES_NUMBER,
                x + 85, y, 80, 25, hWnd, (HMENU)ID_EDIT_DELAY, g_hInst, NULL);
            y += 35;
            
            CreateWindowW(L"STATIC", L"Mouse Button:", WS_VISIBLE | WS_CHILD,
                x, y, 100, 25, hWnd, NULL, g_hInst, NULL);
            g_hComboButton = CreateWindowW(L"COMBOBOX", L"", WS_VISIBLE | WS_CHILD | CBS_DROPDOWNLIST | CBS_HASSTRINGS,
                x + 105, y, 150, 100, hWnd, (HMENU)ID_COMBO_BUTTON, g_hInst, NULL);
            SendMessageW(g_hComboButton, CB_ADDSTRING, 0, (LPARAM)L"Left Button");
            SendMessageW(g_hComboButton, CB_ADDSTRING, 0, (LPARAM)L"Right Button");
            SendMessageW(g_hComboButton, CB_ADDSTRING, 0, (LPARAM)L"Middle Button");
            y += 40;
            
            g_hChkEnabled = CreateWindowW(L"BUTTON", L"Enabled", 
                WS_VISIBLE | WS_CHILD | BS_AUTOCHECKBOX,
                x, y, 100, 25, hWnd, (HMENU)ID_CHK_ENABLED, g_hInst, NULL);
            y += 45;
            
            CreateWindowW(L"BUTTON", L"Save", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x, y, 90, 35, hWnd, (HMENU)ID_BTN_SAVE, g_hInst, NULL);
            CreateWindowW(L"BUTTON", L"Defaults", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x + 100, y, 100, 35, hWnd, (HMENU)ID_BTN_DEFAULT, g_hInst, NULL);
            CreateWindowW(L"BUTTON", L"Apply", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                x + 210, y, 90, 35, hWnd, (HMENU)ID_BTN_APPLY, g_hInst, NULL);
            
            g_hStatus = CreateWindowW(L"STATIC", L"", WS_VISIBLE | WS_CHILD | SS_SUNKEN,
                0, 350, 420, 25, hWnd, (HMENU)ID_STAT_STATUS, g_hInst, NULL);
            
            LoadSettings();
            ApplySettingsToUI();
            
            g_hClickThread = CreateThread(NULL, 0, ClickerThread, NULL, 0, NULL);
            g_hHotkeyThread = CreateThread(NULL, 0, HotkeyThread, NULL, 0, NULL);
            
            g_hKeyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, (HOOKPROC)BindingProc, GetModuleHandleW(NULL), 0);
            g_hMouseHook = SetWindowsHookExW(WH_MOUSE_LL, (HOOKPROC)BindingProc, GetModuleHandleW(NULL), 0);
            
            SetTimer(hWnd, ID_TIMER, 100, NULL);
            break;
        }
        
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            switch (id) {
                case ID_BTN_KEY1:
                    StartBinding(&settings.clickKey1, L"Click Key #1");
                    break;
                case ID_BTN_KEY2:
                    StartBinding(&settings.clickKey2, L"Click Key #2");
                    break;
                case ID_BTN_KEY3:
                    StartBinding(&settings.clickKey3, L"Click Key #3");
                    break;
                case ID_BTN_TOGGLE:
                    StartBinding(&settings.toggleKey, L"Toggle Key");
                    break;
                case ID_BTN_EMERGENCY:
                    StartBinding(&settings.emergencyKey, L"Emergency Stop Key");
                    break;
                case ID_BTN_CLEAR1:
                    ClearBind(&settings.clickKey1);
                    break;
                case ID_BTN_CLEAR2:
                    ClearBind(&settings.clickKey2);
                    break;
                case ID_BTN_CLEAR3:
                    ClearBind(&settings.clickKey3);
                    break;
                case ID_BTN_CLEAR_TOGGLE:
                    ClearBind(&settings.toggleKey);
                    break;
                case ID_BTN_CLEAR_EMERGENCY:
                    ClearBind(&settings.emergencyKey);
                    break;
                case ID_BTN_SAVE:
                    ApplySettingsFromUI();
                    SaveSettings();
                    MessageBoxW(hWnd, L"Settings saved to C:/autoclicker/settings.ini", L"Success", MB_OK | MB_ICONINFORMATION);
                    break;
                case ID_BTN_DEFAULT:
                    ResetToDefaults();
                    break;
                case ID_BTN_APPLY:
                    ApplySettingsFromUI();
                    SaveSettings();
                    break;
            }
            break;
        }
        
        case WM_TIMER:
            if (wParam == ID_TIMER) {
                UpdateStatusBar();
            }
            break;
        
        case WM_DESTROY:
            g_exit = true;
            if (g_hClickThread) WaitForSingleObject(g_hClickThread, 1000);
            if (g_hHotkeyThread) WaitForSingleObject(g_hHotkeyThread, 1000);
            if (g_hKeyboardHook) UnhookWindowsHookEx(g_hKeyboardHook);
            if (g_hMouseHook) UnhookWindowsHookEx(g_hMouseHook);
            PostQuitMessage(0);
            break;
        
        default:
            return DefWindowProcW(hWnd, message, wParam, lParam);
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    g_hInst = hInstance;
    
    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icex);
    
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"AutoClickerClass";
    
    RegisterClassExW(&wc);
    
    g_hWnd = CreateWindowExW(0, L"AutoClickerClass", L"AutoClicker v4.0", 
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 420, 420,
        NULL, NULL, hInstance, NULL);
    
    if (!g_hWnd) return 0;
    
    ShowWindow(g_hWnd, nCmdShow);
    UpdateWindow(g_hWnd);
    
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    return msg.wParam;
}

//𝕔𝕣𝕖𝕒𝕥𝕖𝕕 𝕓𝕪 𝕞𝕞𝕟𝕕𝕕𝕟𝕢𝕨𝕖𝕖