#include <windows.h>
#include <wininet.h>
#include <shellapi.h>
#include <string>
#include <vector>

#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "shell32.lib")

#define ID_BUTTON_SEND 1
HWND hEditInput, hEditChat;

// Глобальные переменные
wchar_t serverIp[256] = L"localhost:3000";
wchar_t userName[256] = L"User_PC";

// 1. Функция загрузки чата с сервера
void UpdateChat() {
    HINTERNET hSession = InternetOpenW(L"TelDesk", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
    if (hSession) {
        std::wstring url = L"http://";
        url += serverIp;
        url += L"/get_messages";

        HINTERNET hConnect = InternetOpenUrlW(hSession, url.c_str(), NULL, 0, INTERNET_FLAG_RELOAD, 0);
        if (hConnect) {
            std::vector<char> buffer(4096);
            DWORD bytesRead;
            std::string fullText = "";

            while (InternetReadFile(hConnect, &buffer[0], buffer.size() - 1, &bytesRead) && bytesRead > 0) {
                buffer[bytesRead] = '\0';
                fullText += &buffer[0];
            }

            // Конвертация UTF-8 в WideChar (чтобы русский текст не ломался)
            int wchars_num = MultiByteToWideChar(CP_UTF8, 0, fullText.c_str(), -1, NULL, 0);
            std::wstring wstr(wchars_num, 0);
            MultiByteToWideChar(CP_UTF8, 0, fullText.c_str(), -1, &wstr[0], wchars_num);

            // Обновляем текст, только если он изменился (чтобы не мерцало)
            wchar_t currentText[32767];
            GetWindowTextW(hEditChat, currentText, 32767);
            if (wstr != currentText) {
                SetWindowTextW(hEditChat, wstr.c_str());
                SendMessage(hEditChat, WM_VSCROLL, SB_BOTTOM, NULL);
            }
            InternetCloseHandle(hConnect);
        }
        InternetCloseHandle(hSession);
    }
}

// 2. Функция работы с конфигом
void LoadConfig() {
    const wchar_t* conf = L".\\config.ini";
    GetPrivateProfileStringW(L"Settings", L"IP", L"localhost:3000", serverIp, 256, conf);
    GetPrivateProfileStringW(L"Settings", L"Name", L"TelDesk", userName, 256, conf);
    WritePrivateProfileStringW(L"Settings", L"IP", serverIp, conf);
    WritePrivateProfileStringW(L"Settings", L"Name", userName, conf);
}

// 3. Функция отправки сообщения
void SendMsg(const wchar_t* text) {
    HINTERNET hSession = InternetOpenW(L"TelDesk", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
    if (hSession) {
        std::wstring url = L"http://";
        url += serverIp;
        url += L"/send?name=";
        url += userName;
        url += L"&text=";
        url += text;

        HINTERNET hConnect = InternetOpenUrlW(hSession, url.c_str(), NULL, 0, INTERNET_FLAG_RELOAD, 0);
        if (hConnect) InternetCloseHandle(hConnect);
        InternetCloseHandle(hSession);
    }
}

// 4. Обработчик событий окна
LRESULT CALLBACK WinProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        hEditChat = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"Подключение к TelDesk...\r\n",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY,
            10, 10, 360, 380, hwnd, NULL, NULL, NULL);

        hEditInput = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 10, 400, 270, 30, hwnd, NULL, NULL, NULL);

        CreateWindowW(L"BUTTON", L"SEND", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            290, 400, 80, 30, hwnd, (HMENU)ID_BUTTON_SEND, NULL, NULL);

        SetTimer(hwnd, 1, 2000, NULL); // Таймер обновления каждые 2 сек
        break;

    case WM_TIMER:
        if (wp == 1) UpdateChat();
        break;

    case WM_COMMAND:
        if (LOWORD(wp) == ID_BUTTON_SEND) {
            wchar_t buf[1024];
            GetWindowTextW(hEditInput, buf, 1024);
            if (wcslen(buf) > 0) {
                SendMsg(buf);
                SetWindowTextW(hEditInput, L"");
                UpdateChat(); // Сразу обновляем после отправки
            }
        }
        break;

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        PostQuitMessage(0);
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// 5. Точка входа
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    LoadConfig();

    // Запуск сервера (укажи правильный путь к папке style)
    system("start cmd /k node style/server.js");
    Sleep(1000);

    std::wstring openUrl = L"http://";
    openUrl += serverIp;
    ShellExecuteW(NULL, L"open", openUrl.c_str(), NULL, NULL, SW_SHOWNORMAL);

    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = WinProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(20, 20, 20));
    wc.lpszClassName = L"TelDeskClass";
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(0, L"TelDeskClass", L"TELDESK",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, 400, 480, NULL, NULL, hInst, NULL);

    if (!hwnd) return 0;

    ShowWindow(hwnd, nShow);
    UpdateChat(); // Первичная загрузка чата

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
