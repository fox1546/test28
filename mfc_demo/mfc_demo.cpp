// mfc_demo.cpp : 定义应用程序的入口点。
//

#include "framework.h"
#include "mfc_demo.h"
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>

#define MAX_LOADSTRING 100
#define ID_TIMER_GAME 1
#define ID_TIMER_FLASH 2

const WCHAR* g_fruitNames[] = {
    L"苹果", L"香蕉", L"橙子", L"西瓜", L"草莓",
    L"葡萄", L"芒果", L"桃子", L"梨子", L"菠萝"
};
const int g_fruitCount = _countof(g_fruitNames);

struct Fruit {
    std::wstring name;
    float x;
    float y;
    float vx;
    float vy;
    bool active;
    bool flash;
    int flashCount;
    COLORREF color;
    int size;
};

struct GameConfig {
    int totalFruits;
    int spawnInterval;
    int minSize;
    int maxSize;
};

struct TrackPoint {
    POINT pos;
    DWORD timestamp;
};

struct GameState {
    bool isRunning;
    int cutCount;
    int pendingCount;
    int spawnedCount;
    std::vector<Fruit> fruits;
    std::vector<TrackPoint> trackPoints;
    GameConfig config;
    POINT lastMousePos;
    bool isMouseDown;
    DWORD lastSpawnTime;
};

HINSTANCE hInst;
WCHAR szTitle[MAX_LOADSTRING];
WCHAR szWindowClass[MAX_LOADSTRING];
GameState g_gameState = { false, 0, 0, 0, {}, {}, {10, 1000, 30, 80}, {-1, -1}, false, 0 };

ATOM MyRegisterClass(HINSTANCE hInstance);
BOOL InitInstance(HINSTANCE, int);
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK About(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK ConfigDlgProc(HWND, UINT, WPARAM, LPARAM);

void InitGameState();
void StartGame(HWND hWnd);
void StopGame(HWND hWnd);
void SpawnFruit(HWND hWnd);
void UpdateFruits(HWND hWnd);
void CheckSlice(HWND hWnd, POINT currentPos);
void DrawGame(HWND hWnd, HDC hdc);
void DrawStatus(HWND hWnd, HDC hdc);
void DrawTrack(HWND hWnd, HDC hdc);
void AddTrackPoint(POINT pt);
void CleanupOldTrackPoints();
COLORREF GetRandomFruitColor();

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
                     _In_opt_ HINSTANCE hPrevInstance,
                     _In_ LPWSTR    lpCmdLine,
                     _In_ int       nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    srand((unsigned int)time(nullptr));

    LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
    LoadStringW(hInstance, IDC_MFCDEMO, szWindowClass, MAX_LOADSTRING);
    MyRegisterClass(hInstance);

    if (!InitInstance(hInstance, nCmdShow))
    {
        return FALSE;
    }

    HACCEL hAccelTable = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_MFCDEMO));

    MSG msg;

    while (GetMessage(&msg, nullptr, 0, 0))
    {
        if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    return (int)msg.wParam;
}

ATOM MyRegisterClass(HINSTANCE hInstance)
{
    WNDCLASSEXW wcex;

    wcex.cbSize = sizeof(WNDCLASSEX);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.cbClsExtra = 0;
    wcex.cbWndExtra = 0;
    wcex.hInstance = hInstance;
    wcex.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_MFCDEMO));
    wcex.hCursor = LoadCursor(nullptr, IDC_CROSS);
    wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wcex.lpszMenuName = MAKEINTRESOURCEW(IDC_MFCDEMO);
    wcex.lpszClassName = szWindowClass;
    wcex.hIconSm = LoadIcon(wcex.hInstance, MAKEINTRESOURCE(IDI_SMALL));

    return RegisterClassExW(&wcex);
}

BOOL InitInstance(HINSTANCE hInstance, int nCmdShow)
{
    hInst = hInstance;

    HWND hWnd = CreateWindowW(szWindowClass, szTitle, WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, 0, 800, 600, nullptr, nullptr, hInstance, nullptr);

    if (!hWnd)
    {
        return FALSE;
    }

    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);

    return TRUE;
}

void InitGameState()
{
    g_gameState.isRunning = false;
    g_gameState.cutCount = 0;
    g_gameState.pendingCount = 0;
    g_gameState.spawnedCount = 0;
    g_gameState.fruits.clear();
    g_gameState.trackPoints.clear();
    g_gameState.lastMousePos = { -1, -1 };
    g_gameState.isMouseDown = false;
    g_gameState.lastSpawnTime = 0;
}

void AddTrackPoint(POINT pt)
{
    TrackPoint tp;
    tp.pos = pt;
    tp.timestamp = GetTickCount();
    g_gameState.trackPoints.push_back(tp);
}

void CleanupOldTrackPoints()
{
    DWORD currentTime = GetTickCount();
    while (!g_gameState.trackPoints.empty())
    {
        if (currentTime - g_gameState.trackPoints[0].timestamp > 1000)
        {
            g_gameState.trackPoints.erase(g_gameState.trackPoints.begin());
        }
        else
        {
            break;
        }
    }
}

void DrawTrack(HWND hWnd, HDC hdc)
{
    if (g_gameState.trackPoints.size() < 2)
        return;

    CleanupOldTrackPoints();

    if (g_gameState.trackPoints.size() < 2)
        return;

    HPEN hPen = CreatePen(PS_SOLID, 3, RGB(255, 100, 100));
    HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);

    DWORD currentTime = GetTickCount();

    for (size_t i = 1; i < g_gameState.trackPoints.size(); i++)
    {
        TrackPoint& tp1 = g_gameState.trackPoints[i - 1];
        TrackPoint& tp2 = g_gameState.trackPoints[i];

        int alpha1 = (int)(255 * (1.0f - (float)(currentTime - tp1.timestamp) / 1000.0f));
        int alpha2 = (int)(255 * (1.0f - (float)(currentTime - tp2.timestamp) / 1000.0f));

        if (alpha1 < 0) alpha1 = 0;
        if (alpha2 < 0) alpha2 = 0;

        int avgAlpha = (alpha1 + alpha2) / 2;
        if (avgAlpha < 30) continue;

        COLORREF lineColor = RGB(
            (255 * avgAlpha) / 255,
            (100 * avgAlpha) / 255,
            (100 * avgAlpha) / 255
        );

        HPEN hTempPen = CreatePen(PS_SOLID, 3, lineColor);
        HPEN hOldTempPen = (HPEN)SelectObject(hdc, hTempPen);

        MoveToEx(hdc, tp1.pos.x, tp1.pos.y, nullptr);
        LineTo(hdc, tp2.pos.x, tp2.pos.y);

        SelectObject(hdc, hOldTempPen);
        DeleteObject(hTempPen);
    }

    SelectObject(hdc, hOldPen);
    DeleteObject(hPen);
}

void StartGame(HWND hWnd)
{
    if (g_gameState.isRunning)
        return;

    InitGameState();
    g_gameState.isRunning = true;
    g_gameState.pendingCount = g_gameState.config.totalFruits;
    g_gameState.lastSpawnTime = GetTickCount();

    SetTimer(hWnd, ID_TIMER_GAME, 30, nullptr);
    InvalidateRect(hWnd, nullptr, TRUE);
}

void StopGame(HWND hWnd)
{
    if (!g_gameState.isRunning)
        return;

    g_gameState.isRunning = false;
    KillTimer(hWnd, ID_TIMER_GAME);
    KillTimer(hWnd, ID_TIMER_FLASH);

    MessageBoxW(hWnd, L"游戏结束！", L"提示", MB_OK | MB_ICONINFORMATION);
    InvalidateRect(hWnd, nullptr, TRUE);
}

COLORREF GetRandomFruitColor()
{
    COLORREF colors[] = {
        RGB(255, 0, 0),
        RGB(255, 200, 0),
        RGB(255, 150, 0),
        RGB(0, 200, 0),
        RGB(255, 50, 100),
        RGB(150, 0, 200),
        RGB(255, 255, 0),
        RGB(255, 100, 100)
    };
    int count = _countof(colors);
    return colors[rand() % count];
}

void SpawnFruit(HWND hWnd)
{
    if (g_gameState.pendingCount <= 0)
        return;

    RECT rc;
    GetClientRect(hWnd, &rc);
    int clientWidth = rc.right - rc.left;
    int clientHeight = rc.bottom - rc.top;

    Fruit fruit;
    fruit.name = g_fruitNames[rand() % g_fruitCount];
    int minSize = g_gameState.config.minSize;
    int maxSize = g_gameState.config.maxSize;
    if (minSize >= maxSize) maxSize = minSize + 1;
    fruit.size = minSize + (rand() % (maxSize - minSize));
    fruit.x = (float)(rand() % (clientWidth - 100) + 50);
    fruit.y = (float)clientHeight;
    fruit.vx = (float)((rand() % 100) - 50) * 0.05f;
    fruit.vy = (float)(-(rand() % 10 + 12));
    fruit.active = true;
    fruit.flash = false;
    fruit.flashCount = 0;
    fruit.color = GetRandomFruitColor();

    g_gameState.fruits.push_back(fruit);
    g_gameState.pendingCount--;
    g_gameState.spawnedCount++;
}

void UpdateFruits(HWND hWnd)
{
    RECT rc;
    GetClientRect(hWnd, &rc);
    int clientHeight = rc.bottom - rc.top;

    for (size_t i = 0; i < g_gameState.fruits.size(); )
    {
        Fruit& fruit = g_gameState.fruits[i];

        if (!fruit.active)
        {
            if (fruit.flash)
            {
                fruit.flashCount++;
                if (fruit.flashCount > 6)
                {
                    g_gameState.fruits.erase(g_gameState.fruits.begin() + i);
                    continue;
                }
            }
            else
            {
                g_gameState.fruits.erase(g_gameState.fruits.begin() + i);
                continue;
            }
        }
        else
        {
            fruit.vy += 0.3f;
            fruit.x += fruit.vx;
            fruit.y += fruit.vy;

            if (fruit.y > clientHeight + 100)
            {
                g_gameState.fruits.erase(g_gameState.fruits.begin() + i);
                continue;
            }
        }
        i++;
    }
}

bool IsPointInFruit(POINT pt, const Fruit& fruit)
{
    float dx = pt.x - fruit.x;
    float dy = pt.y - fruit.y;
    float radius = (float)fruit.size / 2;
    return (dx * dx + dy * dy) <= (radius * radius);
}

void CheckSlice(HWND hWnd, POINT currentPos)
{
    if (!g_gameState.isMouseDown || g_gameState.lastMousePos.x == -1)
        return;

    for (auto& fruit : g_gameState.fruits)
    {
        if (!fruit.active || fruit.flash)
            continue;

        float x1 = (float)g_gameState.lastMousePos.x;
        float y1 = (float)g_gameState.lastMousePos.y;
        float x2 = (float)currentPos.x;
        float y2 = (float)currentPos.y;
        float cx = fruit.x;
        float cy = fruit.y;
        float r = (float)fruit.size / 2;

        float A = x2 - x1;
        float B = y2 - y1;
        float C = x1 - cx;
        float D = y1 - cy;

        float a = A * A + B * B;
        float b = 2 * (A * C + B * D);
        float c = C * C + D * D - r * r;

        float discriminant = b * b - 4 * a * c;

        if (discriminant >= 0)
        {
            float t1 = (-b - sqrt(discriminant)) / (2 * a);
            float t2 = (-b + sqrt(discriminant)) / (2 * a);

            if ((t1 >= 0 && t1 <= 1) || (t2 >= 0 && t2 <= 1) || (t1 < 0 && t2 > 1))
            {
                fruit.active = false;
                fruit.flash = true;
                fruit.flashCount = 0;
                g_gameState.cutCount++;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
        }
    }
}

bool IsGameOver()
{
    if (!g_gameState.isRunning)
        return true;

    if (g_gameState.pendingCount > 0)
        return false;

    for (const auto& fruit : g_gameState.fruits)
    {
        if (fruit.active)
            return false;
    }

    return true;
}

void DrawGame(HWND hWnd, HDC hdc)
{
    RECT rc;
    GetClientRect(hWnd, &rc);

    HBRUSH hBgBrush = CreateSolidBrush(RGB(240, 248, 255));
    FillRect(hdc, &rc, hBgBrush);
    DeleteObject(hBgBrush);

    for (const auto& fruit : g_gameState.fruits)
    {
        if (fruit.flash && (fruit.flashCount % 2 == 1))
            continue;

        int x = (int)fruit.x;
        int y = (int)fruit.y;
        int halfSize = fruit.size / 2;

        HBRUSH hBrush = CreateSolidBrush(fruit.color);
        HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, hBrush);

        Ellipse(hdc, x - halfSize, y - halfSize, x + halfSize, y + halfSize);

        SelectObject(hdc, hOldBrush);
        DeleteObject(hBrush);

        SetTextColor(hdc, RGB(255, 255, 255));
        SetBkMode(hdc, TRANSPARENT);

        HFONT hFont = CreateFontW(20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, L"微软雅黑");
        HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);

        SIZE textSize;
        GetTextExtentPoint32W(hdc, fruit.name.c_str(), (int)fruit.name.length(), &textSize);
        int textX = x - textSize.cx / 2;
        int textY = y - textSize.cy / 2;

        TextOutW(hdc, textX, textY, fruit.name.c_str(), (int)fruit.name.length());

        SelectObject(hdc, hOldFont);
        DeleteObject(hFont);
    }
}

void DrawStatus(HWND hWnd, HDC hdc)
{
    WCHAR buffer[256];

    SetTextColor(hdc, RGB(0, 0, 128));
    SetBkMode(hdc, TRANSPARENT);

    HFONT hFont = CreateFontW(24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, L"微软雅黑");
    HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);

    if (g_gameState.isRunning)
    {
        swprintf_s(buffer, L"已切中: %d / 总计: %d",
            g_gameState.cutCount, g_gameState.config.totalFruits);
        TextOutW(hdc, 20, 20, buffer, (int)wcslen(buffer));

        swprintf_s(buffer, L"待出现: %d", g_gameState.pendingCount);
        TextOutW(hdc, 20, 50, buffer, (int)wcslen(buffer));

        int activeCount = 0;
        for (const auto& f : g_gameState.fruits)
        {
            if (f.active) activeCount++;
        }
        swprintf_s(buffer, L"场上: %d", activeCount);
        TextOutW(hdc, 20, 80, buffer, (int)wcslen(buffer));
    }
    else
    {
        swprintf_s(buffer, L"请点击 目录->配置 设置游戏参数");
        TextOutW(hdc, 20, 20, buffer, (int)wcslen(buffer));
        swprintf_s(buffer, L"然后点击 目录->开始 开始游戏");
        TextOutW(hdc, 20, 50, buffer, (int)wcslen(buffer));
    }

    SelectObject(hdc, hOldFont);
    DeleteObject(hFont);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_COMMAND:
    {
        int wmId = LOWORD(wParam);
        switch (wmId)
        {
        case IDM_CONFIG:
            DialogBox(hInst, MAKEINTRESOURCE(IDD_CONFIGDLG), hWnd, ConfigDlgProc);
            break;
        case IDM_START:
            StartGame(hWnd);
            break;
        case IDM_ABOUT:
            DialogBox(hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, About);
            break;
        case IDM_EXIT:
            StopGame(hWnd);
            DestroyWindow(hWnd);
            break;
        default:
            return DefWindowProc(hWnd, message, wParam, lParam);
        }
    }
    break;

    case WM_TIMER:
    {
        if (wParam == ID_TIMER_GAME)
        {
            DWORD currentTime = GetTickCount();
            if (g_gameState.pendingCount > 0 &&
                currentTime - g_gameState.lastSpawnTime >= (DWORD)g_gameState.config.spawnInterval)
            {
                SpawnFruit(hWnd);
                g_gameState.lastSpawnTime = currentTime;
            }

            UpdateFruits(hWnd);
            InvalidateRect(hWnd, nullptr, FALSE);

            if (IsGameOver())
            {
                StopGame(hWnd);
            }
        }
    }
    break;

    case WM_LBUTTONDOWN:
    {
        g_gameState.isMouseDown = true;
        g_gameState.lastMousePos.x = LOWORD(lParam);
        g_gameState.lastMousePos.y = HIWORD(lParam);
        POINT pt;
        pt.x = LOWORD(lParam);
        pt.y = HIWORD(lParam);
        AddTrackPoint(pt);
    }
    break;

    case WM_MOUSEMOVE:
    {
        POINT currentPos;
        currentPos.x = LOWORD(lParam);
        currentPos.y = HIWORD(lParam);

        if (g_gameState.isMouseDown)
        {
            AddTrackPoint(currentPos);
        }

        if (g_gameState.isMouseDown && g_gameState.isRunning)
        {
            CheckSlice(hWnd, currentPos);
            g_gameState.lastMousePos = currentPos;
        }
    }
    break;

    case WM_LBUTTONUP:
    {
        g_gameState.isMouseDown = false;
        g_gameState.lastMousePos = { -1, -1 };
    }
    break;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);

        DrawGame(hWnd, hdc);
        DrawTrack(hWnd, hdc);
        DrawStatus(hWnd, hdc);

        EndPaint(hWnd, &ps);
    }
    break;

    case WM_DESTROY:
    {
        KillTimer(hWnd, ID_TIMER_GAME);
        KillTimer(hWnd, ID_TIMER_FLASH);
        PostQuitMessage(0);
    }
    break;

    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}

INT_PTR CALLBACK ConfigDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    switch (message)
    {
    case WM_INITDIALOG:
    {
        WCHAR buffer[32];
        swprintf_s(buffer, L"%d", g_gameState.config.totalFruits);
        SetDlgItemTextW(hDlg, IDC_EDIT_FRUITCOUNT, buffer);
        swprintf_s(buffer, L"%d", g_gameState.config.spawnInterval);
        SetDlgItemTextW(hDlg, IDC_EDIT_FREQUENCY, buffer);
        swprintf_s(buffer, L"%d", g_gameState.config.minSize);
        SetDlgItemTextW(hDlg, IDC_EDIT_MINSIZE, buffer);
        swprintf_s(buffer, L"%d", g_gameState.config.maxSize);
        SetDlgItemTextW(hDlg, IDC_EDIT_MAXSIZE, buffer);
        return (INT_PTR)TRUE;
    }

    case WM_COMMAND:
    {
        if (LOWORD(wParam) == IDOK)
        {
            WCHAR buffer[32];
            GetDlgItemTextW(hDlg, IDC_EDIT_FRUITCOUNT, buffer, 32);
            int count = _wtoi(buffer);
            if (count <= 0) count = 10;
            if (count > 100) count = 100;
            g_gameState.config.totalFruits = count;

            GetDlgItemTextW(hDlg, IDC_EDIT_FREQUENCY, buffer, 32);
            int freq = _wtoi(buffer);
            if (freq < 300) freq = 300;
            if (freq > 5000) freq = 5000;
            g_gameState.config.spawnInterval = freq;

            GetDlgItemTextW(hDlg, IDC_EDIT_MINSIZE, buffer, 32);
            int minSize = _wtoi(buffer);
            GetDlgItemTextW(hDlg, IDC_EDIT_MAXSIZE, buffer, 32);
            int maxSize = _wtoi(buffer);

            if (minSize < 20) minSize = 20;
            if (maxSize > 150) maxSize = 150;
            if (minSize > maxSize)
            {
                int temp = minSize;
                minSize = maxSize;
                maxSize = temp;
            }

            g_gameState.config.minSize = minSize;
            g_gameState.config.maxSize = maxSize;

            EndDialog(hDlg, IDOK);
            return (INT_PTR)TRUE;
        }
        else if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, IDCANCEL);
            return (INT_PTR)TRUE;
        }
        break;
    }
    }
    return (INT_PTR)FALSE;
}

INT_PTR CALLBACK About(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    switch (message)
    {
    case WM_INITDIALOG:
        return (INT_PTR)TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}
