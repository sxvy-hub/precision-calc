// Precision Calc - Win32 application core: window, settings, pages, input, history
// Rendering lives in app_paint.cpp; colour themes in theme.cpp.
// SPDX-License-Identifier: MIT

#include "app_internal.h"

#include <cstdio>
#include <cstring>

using namespace Gdiplus;
using calc::CalcError;
using calc::Calculator;
using calc::DigitGrouping;
using calc::EvalResult;
using calc::Value;

namespace ui {
namespace {

inline bool contains(const RectF& r, const PointF& p) {
    return p.X >= r.X && p.X <= r.X + r.Width && p.Y >= r.Y && p.Y <= r.Y + r.Height;
}

// ---------------------------------------------------------------------------------------
// UTF-8 / file helpers
// ---------------------------------------------------------------------------------------

std::wstring widenUtf8(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string narrowUtf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

bool readFileBytes(const std::wstring& path, std::string& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(h, &size) || size.QuadPart < 0 || size.QuadPart > 64LL * 1024 * 1024) {
        CloseHandle(h);
        return false;
    }
    out.resize(static_cast<size_t>(size.QuadPart));
    size_t total = 0;
    while (total < out.size()) {
        DWORD got = 0;
        const DWORD want = static_cast<DWORD>(std::min<size_t>(out.size() - total, 1u << 20));
        if (!ReadFile(h, out.data() + total, want, &got, nullptr) || got == 0) break;
        total += got;
    }
    CloseHandle(h);
    out.resize(total);
    return true;
}

bool writeFileBytes(const std::wstring& path, const std::string& data) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                           nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    size_t total = 0;
    bool ok = true;
    while (total < data.size()) {
        DWORD wrote = 0;
        const DWORD want = static_cast<DWORD>(std::min<size_t>(data.size() - total, 1u << 20));
        if (!WriteFile(h, data.data() + total, want, &wrote, nullptr) || wrote == 0) {
            ok = false;
            break;
        }
        total += wrote;
    }
    CloseHandle(h);
    return ok;
}

std::wstring appDataDirectory() {
    wchar_t appData[MAX_PATH]{};
    const DWORD n = GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return std::wstring();
    std::wstring dir = std::wstring(appData) + L"\\PrecisionCalc";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

std::wstring localTimeHM() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[16]{};
    swprintf(buf, 16, L"%02u:%02u", st.wHour, st.wMinute);
    return buf;
}

std::wstring oneLineField(const std::wstring& s) {
    std::wstring out = s;
    for (wchar_t& c : out) {
        if (c == L'\t' || c == L'\r' || c == L'\n') c = L' ';
    }
    return out;
}

std::wstring trimSpaces(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) ++a;
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) --b;
    return s.substr(a, b - a);
}

std::wstring shortenMiddle(const std::wstring& s, size_t maxLen) {
    if (s.size() <= maxLen) return s;
    const size_t head = (maxLen - 1) * 2 / 3;
    const size_t tail = maxLen - 1 - head;
    return s.substr(0, head) + L"\u2026" + s.substr(s.size() - tail);
}

// ---------------------------------------------------------------------------------------
// DPI awareness / window sizing helpers
// ---------------------------------------------------------------------------------------

constexpr DWORD kWindowStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;

using SetProcessDpiAwarenessContextFn = BOOL(WINAPI*)(HANDLE);
using SetProcessDpiAwarenessFn = HRESULT(WINAPI*)(int);
using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
using AdjustWindowRectExForDpiFn = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);

void enableDpiAwareness() {
    HMODULE user = GetModuleHandleW(L"user32.dll");
    if (user) {
        auto setContext = reinterpret_cast<SetProcessDpiAwarenessContextFn>(
            reinterpret_cast<void*>(GetProcAddress(user, "SetProcessDpiAwarenessContext")));
        // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 == (HANDLE)-4
        if (setContext && setContext(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-4)))) return;
    }
    HMODULE shcore = LoadLibraryW(L"shcore.dll");
    if (shcore) {
        auto setAwareness = reinterpret_cast<SetProcessDpiAwarenessFn>(
            reinterpret_cast<void*>(GetProcAddress(shcore, "SetProcessDpiAwareness")));
        if (setAwareness && SUCCEEDED(setAwareness(2))) {
            FreeLibrary(shcore);
            return;
        }
        FreeLibrary(shcore);
    }
    SetProcessDPIAware();
}

UINT queryWindowDpi(HWND hwnd) {
    HMODULE user = GetModuleHandleW(L"user32.dll");
    if (user) {
        auto getDpi = reinterpret_cast<GetDpiForWindowFn>(
            reinterpret_cast<void*>(GetProcAddress(user, "GetDpiForWindow")));
        if (getDpi) {
            const UINT dpi = getDpi(hwnd);
            if (dpi >= 48) return dpi;
        }
    }
    HDC dc = GetDC(hwnd);
    const int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(hwnd, dc);
    return static_cast<UINT>(std::clamp(dpi, 48, 480));
}

void adjustWindowForDpi(RECT& r, UINT dpi) {
    static auto adjustForDpi = reinterpret_cast<AdjustWindowRectExForDpiFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "AdjustWindowRectExForDpi")));
    if (adjustForDpi && adjustForDpi(&r, kWindowStyle, FALSE, 0, dpi)) return;
    AdjustWindowRectEx(&r, kWindowStyle, FALSE, 0);
}

struct LayoutChoice {
    float scale = 1.0f;
    int outerW = 1000;
    int outerH = 650;
    int clientW = 1000;
    int clientH = 650;
};

void outerSizeForScale(float s, UINT dpi, int& outerW, int& outerH) {
    RECT r{0, 0, static_cast<LONG>(std::lround(kLogicalW * s)), static_cast<LONG>(std::lround(kLogicalH * s))};
    adjustWindowForDpi(r, dpi);
    outerW = r.right - r.left;
    outerH = r.bottom - r.top;
}

// Prefers the monitor's native DPI scale (for crisp, un-resampled rendering). Only when the
// window genuinely cannot fit the work area is the scale reduced, and then with a strict fit.
// A small part of the decorative bottom margin may sit under the taskbar at native scale.
LayoutChoice chooseLayout(UINT dpi, const RECT& work) {
    LayoutChoice out;
    const float native = std::clamp(static_cast<float>(dpi) / 96.0f, 0.55f, 3.0f);
    const int workW = work.right - work.left;
    const int workH = work.bottom - work.top;

    auto fits = [&](float s, bool allowBottomMarginTuck) {
        int ow = 0, oh = 0;
        outerSizeForScale(s, dpi, ow, oh);
        if (ow > workW - 8) return false;
        if (allowBottomMarginTuck) {
            return oh - static_cast<int>(std::lround(16.0f * s)) <= workH - 4;
        }
        return oh <= workH - 8;
    };

    float chosen = native;
    if (!fits(native, true)) {
        float lo = 0.55f;
        float hi = native;
        for (int i = 0; i < 36; ++i) {
            const float mid = (lo + hi) * 0.5f;
            if (fits(mid, false)) lo = mid;
            else hi = mid;
        }
        chosen = lo;
    }

    int ow = 0, oh = 0;
    outerSizeForScale(chosen, dpi, ow, oh);
    out.scale = chosen;
    out.outerW = ow;
    out.outerH = oh;
    out.clientW = static_cast<int>(std::lround(kLogicalW * chosen));
    out.clientH = static_cast<int>(std::lround(kLogicalH * chosen));
    return out;
}

void placeInWorkArea(const RECT& work, int w, int h, int& x, int& y) {
    const int ww = work.right - work.left;
    const int wh = work.bottom - work.top;
    x = work.left + (ww - w) / 2;
    if (x < work.left) x = work.left;
    if (w <= ww && x + w > work.right) x = work.right - w;
    if (h <= wh) y = work.top + (wh - h) / 2;
    else y = work.top;  // only the bottom decorative margin can extend past the work area
}

bool getWorkAreaForWindow(HWND hwnd, RECT& work) {
    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (mon && GetMonitorInfoW(mon, &mi)) {
        work = mi.rcWork;
        return true;
    }
    return SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0) != FALSE;
}

// ---------------------------------------------------------------------------------------
// Keyboard -> button visual mapping helpers
// ---------------------------------------------------------------------------------------

bool endsWith(const std::wstring& s, const std::wstring& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool isAsciiLetter(wchar_t c) {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z');
}

std::wstring trailingLettersLower(const std::wstring& s) {
    std::wstring word;
    for (size_t i = s.size(); i > 0; --i) {
        const wchar_t c = s[i - 1];
        if (!isAsciiLetter(c)) break;
        wchar_t lc = c;
        if (lc >= L'A' && lc <= L'Z') lc = static_cast<wchar_t>(lc - L'A' + L'a');
        word.push_back(lc);
    }
    std::reverse(word.begin(), word.end());
    return word;
}

std::wstring buttonIdForFunctionWord(const std::wstring& word) {
    if (word == L"sin") return L"sin";
    if (word == L"cos") return L"cos";
    if (word == L"tan") return L"tan";
    if (word == L"sqrt") return L"sqrt";
    if (word == L"cbrt") return L"cbrt";
    if (word == L"pi") return L"pi";
    if (word == L"ans") return L"ans";
    return std::wstring();
}

// Identifies the function button that an opening parenthesis belongs to.
std::wstring functionButtonBeforeParen(const std::wstring& input) {
    static const struct {
        const wchar_t* suffix;
        const wchar_t* id;
    } tokens[] = {
        {L"sin(", L"sin"}, {L"cos(", L"cos"}, {L"tan(", L"tan"}, {L"sqrt(", L"sqrt"}, {L"cbrt(", L"cbrt"},
        {L"\u221A(", L"sqrt"}, {L"\u221B(", L"cbrt"},
    };
    for (const auto& t : tokens) {
        if (endsWith(input, t.suffix)) return t.id;
    }
    static const struct {
        const wchar_t* word;
        const wchar_t* id;
    } words[] = {
        {L"sin", L"sin"}, {L"cos", L"cos"}, {L"tan", L"tan"}, {L"sqrt", L"sqrt"}, {L"cbrt", L"cbrt"},
    };
    for (const auto& w : words) {
        const std::wstring name(w.word);
        if (endsWith(input, name)) {
            const size_t before = input.size() - name.size();
            if (before == 0 || !isAsciiLetter(input[before - 1])) return w.id;
        }
    }
    return std::wstring();
}

std::wstring sanitizePasted(const std::wstring& raw) {
    std::wstring out;
    out.reserve(std::min<size_t>(raw.size(), kMaxInput));
    const size_t n = raw.size();
    auto isDigit = [](wchar_t c) { return c >= L'0' && c <= L'9'; };
    for (size_t i = 0; i < n && out.size() < kMaxInput; ++i) {
        wchar_t c = raw[i];
        if (c >= L'0' && c <= L'9') {
            out.push_back(c);
            continue;
        }
        if (c == L'.' || c == L'+' || c == L'-' || c == L'*' || c == L'/' || c == L'^' || c == L'(' || c == L')' ||
            c == L'!' || c == L'\u03C0' || c == L'\u221A' || c == L'\u221B' || c == L'\u00B2' || c == L'\u00B3') {
            out.push_back(c);
            continue;
        }
        if (c == L'\u00D7') {
            out.push_back(L'*');
            continue;
        }
        if (c == L'\u00F7') {
            out.push_back(L'/');
            continue;
        }
        if (c == L'\u2212') {
            out.push_back(L'-');
            continue;
        }
        if (c == L'[') {
            out.push_back(L'(');
            continue;
        }
        if (c == L']') {
            out.push_back(L')');
            continue;
        }
        if ((c == L'e' || c == L'E') && !out.empty() && isDigit(out.back()) && i + 1 < n &&
            (isDigit(raw[i + 1]) || ((raw[i + 1] == L'+' || raw[i + 1] == L'-') && i + 2 < n && isDigit(raw[i + 2])))) {
            out.push_back(L'e');
            continue;
        }
        if (isAsciiLetter(c)) {
            size_t j = i;
            std::wstring word;
            while (j < n && isAsciiLetter(raw[j])) {
                wchar_t lc = raw[j];
                if (lc >= L'A' && lc <= L'Z') lc = static_cast<wchar_t>(lc - L'A' + L'a');
                word.push_back(lc);
                ++j;
            }
            std::wstring tok;
            if (word == L"sin") tok = L"sin(";
            else if (word == L"cos") tok = L"cos(";
            else if (word == L"tan") tok = L"tan(";
            else if (word == L"sqrt") tok = L"\u221A(";
            else if (word == L"cbrt") tok = L"\u221B(";
            else if (word == L"pi") tok = L"\u03C0";
            else if (word == L"ans") tok = L"ans";
            if (!tok.empty()) {
                if (out.size() + tok.size() > kMaxInput) break;
                out += tok;
                i = j - 1;
                if (tok.back() == L'(') {
                    size_t k = i + 1;
                    while (k < n && (raw[k] == L' ' || raw[k] == L'\t')) ++k;
                    if (k < n && raw[k] == L'(') i = k;
                }
            } else {
                i = j - 1;
            }
            continue;
        }
        // Other characters (spaces, commas, percent, Chinese text ...) are ignored.
    }
    return out;
}

}  // namespace

// ---------------------------------------------------------------------------------------
// Startup
// ---------------------------------------------------------------------------------------

int App::run(HINSTANCE instance, int showCommand) {
    (void)showCommand;
    instance_ = instance;
    enableDpiAwareness();

    loadSettings();
    themeMode_ = (themeMode_ == ThemeMode::Light) ? ThemeMode::Light : ThemeMode::Dark;
    theme_ = makeTheme(themeMode_ == ThemeMode::Light);
    calc_.setGrouping(groupingMode_);

    // The onboarding page is shown exactly once per installation (per user profile). The
    // marker is written immediately, so simply closing the welcome page still counts as seen.
    const bool firstLaunch = !firstRunDone_;
    if (firstLaunch) {
        firstRunDone_ = true;
        saveSettings();
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &App::wndProcThunk;
    wc.hInstance = instance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance_, MAKEINTRESOURCEW(101));
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = wc.hIcon;
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"PrecisionCalcWindow";
    RegisterClassExW(&wc);

    if (!CreateWindowExW(0, L"PrecisionCalcWindow", L"Precision Calc \u00B7 高精度计算器", kWindowStyle, 0, 0, 1000,
                         650, nullptr, nullptr, instance_, this)) {
        MessageBoxW(nullptr, L"创建计算器窗口失败。", L"Precision Calc", MB_ICONERROR | MB_OK);
        return 1;
    }

    const UINT dpi = queryWindowDpi(hwnd_);
    RECT work{};
    if (!getWorkAreaForWindow(hwnd_, work)) {
        work = RECT{0, 0, 1280, 720};
    }
    const LayoutChoice lc = chooseLayout(dpi, work);
    int x = 0, y = 0;
    placeInWorkArea(work, lc.outerW, lc.outerH, x, y);
    SetWindowPos(hwnd_, nullptr, x, y, lc.outerW, lc.outerH, SWP_NOZORDER | SWP_NOACTIVATE);
    scale_ = lc.scale;
    RECT client{};
    GetClientRect(hwnd_, &client);
    pixelW_ = std::max<int>(1, client.right - client.left);
    pixelH_ = std::max<int>(1, client.bottom - client.top);

    computeGeometry();
    initGraphics();
    loadHistory();
    recalcHistoryMetrics();
    resetInitialView();
    applyTitleBarTheme();

    currentPage_ = firstLaunch ? Page::Welcome : Page::Calculator;
    SetWindowTextW(hwnd_, currentPage_ == Page::Welcome ? L"Precision Calc \u00B7 开始"
                                                         : L"Precision Calc \u00B7 高精度计算器");
    buildControls(currentPage_);
    syncButtons();

    ShowWindow(hwnd_, SW_SHOWNORMAL);
    UpdateWindow(hwnd_);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void App::applyTitleBarTheme() {
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    auto setAttr = reinterpret_cast<DwmSetWindowAttributeFn>(
        reinterpret_cast<void*>(GetProcAddress(dwm, "DwmSetWindowAttribute")));
    if (setAttr) {
        const BOOL dark = theme_.light ? FALSE : TRUE;
        setAttr(hwnd_, 20, &dark, sizeof(dark));  // DWMWA_USE_IMMERSIVE_DARK_MODE
        setAttr(hwnd_, 19, &dark, sizeof(dark));  // older Windows 10 build
        const COLORREF caption = theme_.light ? RGB(244, 248, 255) : RGB(8, 14, 26);
        setAttr(hwnd_, 35, &caption, sizeof(caption));  // DWMWA_CAPTION_COLOR (Windows 11)
        const COLORREF text = theme_.light ? RGB(24, 38, 62) : RGB(235, 243, 255);
        setAttr(hwnd_, 36, &text, sizeof(text));        // DWMWA_TEXT_COLOR (Windows 11)
        const COLORREF border = theme_.light ? RGB(201, 217, 237) : RGB(42, 65, 99);
        setAttr(hwnd_, 34, &border, sizeof(border));    // DWMWA_BORDER_COLOR (Windows 11)
    }
    FreeLibrary(dwm);
}

Font* App::addFont(std::initializer_list<const wchar_t*> families, float logicalPx, int style) {
    const wchar_t* chosen = L"Segoe UI";
    for (const wchar_t* name : families) {
        FontFamily family(name);
        if (family.GetLastStatus() == Ok) {
            chosen = name;
            break;
        }
    }
    fonts_.push_back(std::make_unique<Font>(chosen, logicalPx * scale_, style, UnitPixel));
    if (fonts_.back()->GetLastStatus() != Ok) {
        fonts_.pop_back();
        fonts_.push_back(std::make_unique<Font>(L"Segoe UI", logicalPx * scale_, style, UnitPixel));
    }
    return fonts_.back().get();
}

bool App::initGraphics() {
    fonts_.clear();
    buttons_.clear();
    ansIndex_ = -1;
    back_.reset();
    bg_.reset();

    const std::initializer_list<const wchar_t*> yaHei = {L"Microsoft YaHei UI", L"Microsoft YaHei", L"Segoe UI"};
    const std::initializer_list<const wchar_t*> segoe = {L"Segoe UI", L"Arial"};
    const std::initializer_list<const wchar_t*> symbol = {L"Segoe UI Symbol", L"Segoe UI", L"Arial"};
    const std::initializer_list<const wchar_t*> mono = {L"Consolas", L"Cascadia Mono", L"Courier New"};

    fUi11_ = addFont(yaHei, 11.0f, FontStyleRegular);
    fUi11b_ = addFont(yaHei, 11.0f, FontStyleBold);
    fUi12_ = addFont(yaHei, 12.2f, FontStyleRegular);
    fUi12b_ = addFont(yaHei, 12.2f, FontStyleBold);
    fUi13_ = addFont(yaHei, 13.2f, FontStyleRegular);
    fUi14b_ = addFont(yaHei, 14.5f, FontStyleBold);
    fUi15b_ = addFont(yaHei, 15.5f, FontStyleBold);
    fUi17b_ = addFont(yaHei, 17.5f, FontStyleBold);
    fChip_ = addFont(yaHei, 11.0f, FontStyleBold);
    fChipNum_ = addFont(segoe, 11.0f, FontStyleBold);
    fExpr_ = addFont(segoe, 19.5f, FontStyleRegular);
    fRes38_ = addFont(segoe, 39.0f, FontStyleBold);
    fRes30_ = addFont(segoe, 31.0f, FontStyleBold);
    fRes23_ = addFont(segoe, 24.0f, FontStyleBold);
    fResErr_ = addFont(yaHei, 32.0f, FontStyleBold);
    fResLong_ = addFont(mono, 16.5f, FontStyleRegular);
    fResLongLarge_ = addFont(mono, 18.6f, FontStyleRegular);
    fHistRes_ = addFont(segoe, 17.5f, FontStyleBold);
    fHistExpr_ = addFont(segoe, 13.2f, FontStyleRegular);
    fHistStatus_ = addFont(yaHei, 10.6f, FontStyleRegular);
    fBtnDigit_ = addFont(segoe, 26.5f, FontStyleBold);
    fBtnOp_ = addFont(symbol, 26.0f, FontStyleBold);
    fBtnEq_ = addFont(segoe, 34.0f, FontStyleBold);
    fBtnSci_ = addFont(segoe, 22.0f, FontStyleRegular);
    fBtnSciBold_ = addFont(segoe, 19.5f, FontStyleBold);
    fBtnRoot_ = addFont(symbol, 21.5f, FontStyleRegular);
    fBtnParen_ = addFont(segoe, 26.0f, FontStyleRegular);
    fBtnDeg_ = addFont(segoe, 15.0f, FontStyleBold);
    fBtnAction_ = addFont(segoe, 20.0f, FontStyleBold);
    fBtnBack_ = addFont(symbol, 24.0f, FontStyleRegular);
    fBtnPi_ = addFont(symbol, 27.0f, FontStyleRegular);
    fBtnPm_ = addFont(symbol, 25.0f, FontStyleRegular);

    // welcome & settings page fonts
    fPageKicker_ = addFont(yaHei, 13.0f, FontStyleBold);
    fPageLead_ = addFont(yaHei, 20.5f, FontStyleBold);
    fPageSub_ = addFont(yaHei, 13.2f, FontStyleRegular);
    fFeatureTitle_ = addFont(yaHei, 14.2f, FontStyleBold);
    fFeatureDesc_ = addFont(yaHei, 11.2f, FontStyleRegular);
    fFeatureIcon_ = addFont(symbol, 18.0f, FontStyleBold);
    fNoteTitle_ = addFont(yaHei, 14.0f, FontStyleBold);
    fNoteText_ = addFont(yaHei, 12.0f, FontStyleRegular);
    fBtnPrimary_ = addFont(yaHei, 15.0f, FontStyleBold);
    fBtnSecondary_ = addFont(yaHei, 12.5f, FontStyleBold);
    fSettingsTitle_ = addFont(yaHei, 23.0f, FontStyleBold);
    fSectionTitle_ = addFont(yaHei, 15.5f, FontStyleBold);
    fSectionSub_ = addFont(yaHei, 11.4f, FontStyleRegular);
    fOptionTitle_ = addFont(yaHei, 14.2f, FontStyleBold);
    fOptionDesc_ = addFont(yaHei, 10.8f, FontStyleRegular);
    fOptionExample_ = addFont(segoe, 18.0f, FontStyleBold);
    fSettingsFoot_ = addFont(yaHei, 11.0f, FontStyleRegular);

    buildButtons();
    buildBackground();
    return bg_ && bg_->GetLastStatus() == Ok;
}

void App::buildButtons() {
    buttons_.clear();
    ansIndex_ = -1;
    struct Def {
        const wchar_t* id;
        const wchar_t* label;
        int col;
        int row;
        BtnKind kind;
        const Font* font;
        int rowSpan;
    };
    const Def defs[] = {
        {L"deg", L"DEG", 0, 0, BtnKind::Sci, fBtnDeg_, 1},
        {L"sin", L"sin", 1, 0, BtnKind::Sci, fBtnSci_, 1},
        {L"cos", L"cos", 2, 0, BtnKind::Sci, fBtnSci_, 1},
        {L"tan", L"tan", 3, 0, BtnKind::Sci, fBtnSci_, 1},
        {L"AC", L"AC", 4, 0, BtnKind::Action, fBtnAction_, 1},

        {L"!", L"x!", 0, 1, BtnKind::Sci, fBtnSciBold_, 1},
        {L"sq", L"x\u00B2", 1, 1, BtnKind::Sci, fBtnSci_, 1},
        {L"cube", L"x\u00B3", 2, 1, BtnKind::Sci, fBtnSci_, 1},
        {L"^", L"x\u02B8", 3, 1, BtnKind::Sci, fBtnSci_, 1},
        {L"BKSP", L"\u232B", 4, 1, BtnKind::Action, fBtnBack_, 1},

        {L"sqrt", L"\u221Ax", 0, 2, BtnKind::Sci, fBtnRoot_, 1},
        {L"cbrt", L"\u221Bx", 1, 2, BtnKind::Sci, fBtnRoot_, 1},
        {L"(", L"(", 2, 2, BtnKind::Sci, fBtnParen_, 1},
        {L")", L")", 3, 2, BtnKind::Sci, fBtnParen_, 1},
        {L"recip", L"1/x", 4, 2, BtnKind::Sci, fBtnSciBold_, 1},

        {L"7", L"7", 0, 3, BtnKind::Digit, fBtnDigit_, 1},
        {L"8", L"8", 1, 3, BtnKind::Digit, fBtnDigit_, 1},
        {L"9", L"9", 2, 3, BtnKind::Digit, fBtnDigit_, 1},
        {L"/", L"\u00F7", 3, 3, BtnKind::Operator, fBtnOp_, 1},
        {L"pi", L"\u03C0", 4, 3, BtnKind::Constant, fBtnPi_, 1},

        {L"4", L"4", 0, 4, BtnKind::Digit, fBtnDigit_, 1},
        {L"5", L"5", 1, 4, BtnKind::Digit, fBtnDigit_, 1},
        {L"6", L"6", 2, 4, BtnKind::Digit, fBtnDigit_, 1},
        {L"*", L"\u00D7", 3, 4, BtnKind::Operator, fBtnOp_, 1},
        {L"ans", L"Ans", 4, 4, BtnKind::Constant, fBtnSciBold_, 1},

        {L"1", L"1", 0, 5, BtnKind::Digit, fBtnDigit_, 1},
        {L"2", L"2", 1, 5, BtnKind::Digit, fBtnDigit_, 1},
        {L"3", L"3", 2, 5, BtnKind::Digit, fBtnDigit_, 1},
        {L"-", L"\u2212", 3, 5, BtnKind::Operator, fBtnOp_, 1},
        {L"=", L"=", 4, 5, BtnKind::Equals, fBtnEq_, 2},

        {L"pm", L"\u00B1", 0, 6, BtnKind::Digit, fBtnPm_, 1},
        {L"0", L"0", 1, 6, BtnKind::Digit, fBtnDigit_, 1},
        {L".", L".", 2, 6, BtnKind::Digit, fBtnDigit_, 1},
        {L"+", L"+", 3, 6, BtnKind::Operator, fBtnOp_, 1},
    };

    for (const Def& d : defs) {
        Button b;
        b.id = d.id;
        b.label = d.label;
        b.kind = d.kind;
        b.font = d.font;
        b.rect = RectF(kMargin + d.col * (kKeyW + kKeyGap), kKeypadY + d.row * (kKeyH + kKeyGap), kKeyW,
                       kKeyH + (d.rowSpan - 1) * (kKeyH + kKeyGap));
        if (b.id == L"ans") ansIndex_ = static_cast<int>(buttons_.size());
        buttons_.push_back(std::move(b));
    }
    syncButtons();
}

void App::computeGeometry() {
    dispRect_ = RectF(kMargin, kMargin, kMainW, kDispH);
    histRect_ = RectF(kHistX, kMargin, kHistW, kLogicalH - 2 * kMargin);

    // top-right display chips, left to right: DEG/RAD, 复制, 设置
    settingsRect_ = RectF(dispRect_.X + dispRect_.Width - 20.0f - 48.0f, dispRect_.Y + 11.0f, 48.0f, 24.0f);
    copyRect_ = RectF(settingsRect_.X - 6.0f - 50.0f, dispRect_.Y + 11.0f, 50.0f, 24.0f);
    modeRect_ = RectF(copyRect_.X - 6.0f - 42.0f, dispRect_.Y + 11.0f, 42.0f, 24.0f);

    clearRect_ = RectF(histRect_.X + histRect_.Width - 14.0f - 48.0f, histRect_.Y + 13.0f, 48.0f, 26.0f);
    histView_ = RectF(histRect_.X + 10.0f, histRect_.Y + 58.0f, histRect_.Width - 26.0f, histRect_.Height - 88.0f);
    histTrackX_ = histRect_.X + histRect_.Width - 11.5f;

    // welcome page
    welcomeCardRect_ = RectF(64.0f, 32.0f, 872.0f, 586.0f);
    welcomeEnterRect_ = RectF(welcomeCardRect_.X + welcomeCardRect_.Width - 52.0f - 216.0f,
                              welcomeCardRect_.Y + 512.0f, 216.0f, 48.0f);

    // settings page
    setBackRect_ = RectF(28.0f, 23.0f, 96.0f, 36.0f);
    themeDarkRect_ = RectF(96.0f, 152.0f, 396.0f, 82.0f);
    themeLightRect_ = RectF(508.0f, 152.0f, 396.0f, 82.0f);
    groupRects_[0] = RectF(96.0f, 324.0f, 256.0f, 100.0f);
    groupRects_[1] = RectF(372.0f, 324.0f, 256.0f, 100.0f);
    groupRects_[2] = RectF(648.0f, 324.0f, 256.0f, 100.0f);
    reshowRect_ = RectF(710.0f, 498.0f, 196.0f, 44.0f);
}

void App::rebuildForDpi(UINT newDpi, const RECT* /*suggested*/) {
    RECT work{};
    if (!getWorkAreaForWindow(hwnd_, work)) work = RECT{0, 0, 1280, 720};
    const UINT dpi = newDpi >= 48 ? newDpi : 96;
    const LayoutChoice lc = chooseLayout(dpi, work);
    scale_ = lc.scale;
    int x = 0, y = 0;
    placeInWorkArea(work, lc.outerW, lc.outerH, x, y);
    SetWindowPos(hwnd_, nullptr, x, y, lc.outerW, lc.outerH, SWP_NOZORDER | SWP_NOACTIVATE);

    RECT client{};
    GetClientRect(hwnd_, &client);
    pixelW_ = std::max<int>(1, client.right - client.left);
    pixelH_ = std::max<int>(1, client.bottom - client.top);

    computeGeometry();
    initGraphics();
    buildControls(currentPage_);
    syncButtons();

    mouseInside_ = false;
    hoverBtn_ = -1;
    pressedBtn_ = -1;
    hoverControl_ = -1;
    pressedControl_ = -1;
    hoverChip_ = ChipId::None;
    pressedChip_ = ChipId::None;
    hoverHist_ = -1;
    histPressedIdx_ = -1;
    draggingHist_ = false;
    copyHover_ = copyTarget_ = 0.0f;
    modeHover_ = modeTarget_ = 0.0f;
    clearHover_ = clearTarget_ = 0.0f;
    settingsHover_ = settingsTarget_ = 0.0f;
    wrapDirty_ = true;
    applyTitleBarTheme();
    InvalidateRect(hwnd_, nullptr, TRUE);
}

// ---------------------------------------------------------------------------------------
// Settings persistence & pages
// ---------------------------------------------------------------------------------------

std::wstring App::settingsFilePath() {
    const std::wstring dir = appDataDirectory();
    return dir.empty() ? std::wstring() : dir + L"\\settings.tsv";
}

std::wstring App::historyFilePath() {
    const std::wstring dir = appDataDirectory();
    return dir.empty() ? std::wstring() : dir + L"\\history.tsv";
}

void App::loadSettings() {
    firstRunDone_ = false;
    themeMode_ = ThemeMode::Dark;
    groupingMode_ = DigitGrouping::None;
    settingsLoaded_ = true;

    const std::wstring path = settingsFilePath();
    if (path.empty()) return;
    std::string bytes;
    if (!readFileBytes(path, bytes) || bytes.empty()) return;
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEF &&
        static_cast<unsigned char>(bytes[1]) == 0xBB && static_cast<unsigned char>(bytes[2]) == 0xBF) {
        bytes.erase(0, 3);
    }
    const std::wstring text = widenUtf8(bytes);
    size_t start = 0;
    bool first = true;
    while (start <= text.size()) {
        size_t end = text.find(L'\n', start);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = text.substr(start, end - start);
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        start = end + 1;
        if (first) {
            first = false;
            if (line != L"PCALC_SETTINGS_V1") return;
            continue;
        }
        const size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        const std::wstring key = trimSpaces(line.substr(0, eq));
        const std::wstring value = trimSpaces(line.substr(eq + 1));
        if (key == L"first_run_done") {
            firstRunDone_ = (value == L"1" || value == L"true");
        } else if (key == L"theme") {
            if (value == L"light") themeMode_ = ThemeMode::Light;
            else if (value == L"dark") themeMode_ = ThemeMode::Dark;
        } else if (key == L"grouping") {
            if (value == L"three") groupingMode_ = DigitGrouping::Three;
            else if (value == L"four") groupingMode_ = DigitGrouping::Four;
            else groupingMode_ = DigitGrouping::None;
        }
    }
}

void App::saveSettings() {
    const std::wstring path = settingsFilePath();
    if (path.empty()) return;
    std::wstring text = L"PCALC_SETTINGS_V1\n";
    text += L"first_run_done=";
    text += firstRunDone_ ? L"1" : L"0";
    text += L"\ntheme=";
    text += themeMode_ == ThemeMode::Light ? L"light" : L"dark";
    text += L"\ngrouping=";
    switch (groupingMode_) {
        case DigitGrouping::Three: text += L"three"; break;
        case DigitGrouping::Four: text += L"four"; break;
        default: text += L"none"; break;
    }
    text += L"\n";
    writeFileBytes(path, narrowUtf8(text));
}

void App::buildControls(Page page) {
    controls_.clear();
    auto add = [this](const wchar_t* id, const RectF& rect) {
        UiControl c;
        c.id = id;
        c.rect = rect;
        controls_.push_back(std::move(c));
    };
    if (page == Page::Welcome) {
        add(L"welcome_enter", welcomeEnterRect_);
    } else if (page == Page::Settings) {
        add(L"settings_back", setBackRect_);
        add(L"theme_dark", themeDarkRect_);
        add(L"theme_light", themeLightRect_);
        add(L"group_none", groupRects_[0]);
        add(L"group_three", groupRects_[1]);
        add(L"group_four", groupRects_[2]);
        add(L"reshow_welcome", reshowRect_);
    }
    hoverControl_ = -1;
    pressedControl_ = -1;
}

UiControl* App::findControl(const std::wstring& id) {
    for (UiControl& c : controls_) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

const UiControl* App::findControl(const std::wstring& id) const {
    for (const UiControl& c : controls_) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

void App::enterPage(Page page) {
    currentPage_ = page;
    SetWindowTextW(hwnd_, page == Page::Welcome ? L"Precision Calc \u00B7 开始"
                                                : (page == Page::Settings ? L"Precision Calc \u00B7 设置"
                                                                          : L"Precision Calc \u00B7 高精度计算器"));
    buildControls(page);
    hoverBtn_ = -1;
    pressedBtn_ = -1;
    hoverChip_ = ChipId::None;
    pressedChip_ = ChipId::None;
    hoverHist_ = -1;
    histPressedIdx_ = -1;
    draggingHist_ = false;
    for (Button& b : buttons_) {
        b.pressed = false;
        b.pulse = 0.0f;
    }
    for (UiControl& c : controls_) {
        c.pressed = false;
        c.pulse = 0.0f;
    }
    copyTarget_ = modeTarget_ = clearTarget_ = settingsTarget_ = 0.0f;
    copyHover_ = modeHover_ = clearHover_ = settingsHover_ = 0.0f;
    wrapDirty_ = true;
    if (mouseInside_) refreshHover(mouseLogical_);
    else refreshHover(PointF(-1000.0f, -1000.0f));
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::activateControl(const std::wstring& id) {
    if (id == L"welcome_enter") {
        enterPage(Page::Calculator);
    } else if (id == L"settings_back") {
        enterPage(Page::Calculator);
    } else if (id == L"reshow_welcome") {
        enterPage(Page::Welcome);
    } else if (id == L"theme_dark") {
        applyThemeMode(ThemeMode::Dark, true);
    } else if (id == L"theme_light") {
        applyThemeMode(ThemeMode::Light, true);
    } else if (id == L"group_none") {
        applyGrouping(DigitGrouping::None, true);
    } else if (id == L"group_three") {
        applyGrouping(DigitGrouping::Three, true);
    } else if (id == L"group_four") {
        applyGrouping(DigitGrouping::Four, true);
    }
}

void App::pulseControl(const std::wstring& id) {
    if (UiControl* c = findControl(id)) {
        c->pulse = 1.0f;
        ensureTimer();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void App::applyThemeMode(ThemeMode mode, bool persist) {
    if (themeMode_ == mode) return;
    themeMode_ = mode;
    theme_ = makeTheme(mode == ThemeMode::Light);
    if (persist) saveSettings();
    if (hwnd_) {
        applyTitleBarTheme();
        buildBackground();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void App::applyGrouping(DigitGrouping grouping, bool persist) {
    groupingMode_ = grouping;
    calc_.setGrouping(grouping);
    refreshGroupingDisplays();
    if (persist) saveSettings();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::refreshGroupingDisplays() {
    // Current result: only the presentation changes; the stored Value and plain stay the same.
    if (!hasError_ && !pending_) {
        const EvalResult nv = calc_.formatValue(view_.value);
        view_.display = nv.display;
        view_.plain = nv.plain;
        view_.scientific = nv.scientific;
        wrapDirty_ = true;
        displayScroll_ = 0;
    }

    // History entries are re-rendered in the new grouping. Persisted entries (no Value yet)
    // are parsed lazily from their plain result the first time a regrouping is requested.
    bool changed = false;
    for (HistoryEntry& e : history_) {
        if (e.hasValue) {
            const EvalResult nv = calc_.formatValue(e.value);
            e.full.display = nv.display;
            e.full.plain = nv.plain;
            e.full.scientific = nv.scientific;
            e.resultShort = shortenMiddle(nv.display, 48);
            changed = true;
        } else if (!e.plain.empty()) {
            try {
                EvalResult er = calc_.evaluate(e.plain, false);
                er.status = e.status;
                er.approx = e.approx;
                e.hasValue = true;
                e.value = er.value;
                e.full = er;
                e.resultShort = shortenMiddle(er.display, 48);
                changed = true;
            } catch (const CalcError&) {
                // Keep the previously stored short result if the plain form cannot be parsed.
            }
        }
    }
    if (changed) saveHistory();
}

// ---------------------------------------------------------------------------------------
// Calculator state handling
// ---------------------------------------------------------------------------------------

void App::syncButtons() {
    if (ansIndex_ >= 0 && ansIndex_ < static_cast<int>(buttons_.size())) {
        buttons_[ansIndex_].enabled = calc_.hasAns();
    }
}

Button* App::findButton(const std::wstring& id) {
    for (Button& b : buttons_) {
        if (b.id == id) return &b;
    }
    return nullptr;
}

void App::resetInitialView() {
    view_ = EvalResult{};
    view_.display = L"0";
    view_.plain = L"0";
    view_.status = L"输入表达式开始计算";
    view_.approx = false;
    view_.scientific = false;
}

void App::applyValidResult(const EvalResult& r) {
    view_ = r;
    pending_ = false;
    pendingHeavy_ = false;
    hasError_ = false;
    resultValid_ = true;
    wrapDirty_ = true;
    displayScroll_ = 0;
}

void App::setPending(bool heavy) {
    pending_ = true;
    pendingHeavy_ = heavy;
    hasError_ = false;
    resultValid_ = false;
    wrapDirty_ = true;
    displayScroll_ = 0;
}

bool App::shouldSkipPreview() const {
    if (input_.size() > 120) return true;
    bool hasBang = false;
    bool hasCaret = false;
    size_t maxRun = 0;
    size_t run = 0;
    for (wchar_t c : input_) {
        if (c >= L'0' && c <= L'9') {
            ++run;
            maxRun = std::max(maxRun, run);
        } else {
            if (c == L'!') hasBang = true;
            if (c == L'^') hasCaret = true;
            run = 0;
        }
    }
    if (hasBang && maxRun >= 4) return true;
    if (hasCaret && (input_.size() > 16 || maxRun >= 5)) return true;
    return false;
}

void App::updatePreview() {
    if (input_.empty()) {
        resetInitialView();
        pending_ = false;
        pendingHeavy_ = false;
        hasError_ = false;
        resultValid_ = true;
        wrapDirty_ = true;
        displayScroll_ = 0;
        return;
    }
    if (shouldSkipPreview()) {
        setPending(true);
        return;
    }
    try {
        EvalResult r = calc_.evaluate(input_, false);
        applyValidResult(r);
    } catch (const CalcError&) {
        setPending(false);
    }
}

void App::commitEquals() {
    if (input_.empty() || justCalculated_) return;
    try {
        EvalResult r = calc_.evaluate(input_, true);
        input_ = calc::balanceParentheses(input_);
        justCalculated_ = true;
        hasError_ = false;
        errorMsg_.clear();
        applyValidResult(r);
        syncButtons();
        addHistory(calc::prettyExpression(input_), r);
    } catch (const CalcError& e) {
        hasError_ = true;
        errorMsg_ = e.message();
        pending_ = false;
        pendingHeavy_ = false;
        resultValid_ = false;
        justCalculated_ = false;
        wrapDirty_ = true;
        displayScroll_ = 0;
    }
}

void App::afterEdit() {
    hasError_ = false;
    errorMsg_.clear();
    justCalculated_ = false;
    updatePreview();
    ensureTimer();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::startFresh(const std::wstring& seed) {
    if (seed.size() > kMaxInput) {
        toast(L"表达式过长（上限 5000 字符）");
        return;
    }
    input_ = seed;
    justCalculated_ = false;
    hasError_ = false;
    errorMsg_.clear();
    updatePreview();
    ensureTimer();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::applyUnaryToAns(const std::wstring& expression) {
    input_ = expression;
    justCalculated_ = false;
    hasError_ = false;
    errorMsg_.clear();
    commitEquals();
    ensureTimer();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

bool App::canAppend(size_t extra) {
    if (input_.size() + extra > kMaxInput) {
        toast(L"表达式过长（上限 5000 字符）");
        return false;
    }
    return true;
}

void App::toast(const std::wstring& message) {
    toast_ = message;
    toastUntil_ = GetTickCount64() + 1500;
    ensureTimer();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::pulseButton(const std::wstring& id) {
    Button* b = findButton(id);
    if (!b || !b->enabled) return;
    b->pulse = 1.0f;
    ensureTimer();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::pulseTypedWord() {
    const std::wstring word = trailingLettersLower(input_);
    const std::wstring id = buttonIdForFunctionWord(word);
    if (!id.empty()) pulseButton(id);
}

// ---------------------------------------------------------------------------------------
// Input actions (logic unchanged from the original calculator)
// ---------------------------------------------------------------------------------------

void App::handleDigit(wchar_t d) {
    if (justCalculated_ || hasError_) {
        startFresh(std::wstring(1, d));
        return;
    }
    if (!canAppend(1)) return;
    input_.push_back(d);
    afterEdit();
}

void App::handleLetter(wchar_t letter) {
    const wchar_t lc = (letter >= L'A' && letter <= L'Z') ? static_cast<wchar_t>(letter - L'A' + L'a') : letter;
    if (justCalculated_ || hasError_) {
        startFresh(std::wstring(1, lc));
        return;
    }
    if (!canAppend(1)) return;
    input_.push_back(lc);
    afterEdit();
}

void App::handleDot() {
    if (justCalculated_ || hasError_) {
        startFresh(L"0.");
        return;
    }
    bool hasDot = false;
    size_t i = input_.size();
    while (i > 0 && ((input_[i - 1] >= L'0' && input_[i - 1] <= L'9') || input_[i - 1] == L'.')) {
        if (input_[i - 1] == L'.') hasDot = true;
        --i;
    }
    if (hasDot) return;
    const bool afterNumber = !input_.empty() && input_.back() >= L'0' && input_.back() <= L'9';
    const size_t extra = afterNumber ? 1 : 2;
    if (!canAppend(extra)) return;
    if (!afterNumber) input_.push_back(L'0');
    input_.push_back(L'.');
    afterEdit();
}

void App::stripTrailingOperator() {
    if (input_.empty()) return;
    if (input_.back() == L'-') {
        if (input_.size() == 1) {
            input_.pop_back();
            return;
        }
        const wchar_t prev = input_[input_.size() - 2];
        if (prev == L'+' || prev == L'-' || prev == L'*' || prev == L'/' || prev == L'^' || prev == L'(') {
            input_.pop_back();
            if (!input_.empty()) {
                const wchar_t now = input_.back();
                if (now == L'+' || now == L'-' || now == L'*' || now == L'/' || now == L'^') input_.pop_back();
            }
            return;
        }
    }
    const wchar_t back = input_.back();
    if (back == L'+' || back == L'-' || back == L'*' || back == L'/' || back == L'^') input_.pop_back();
}

void App::handleBinaryOperator(wchar_t op) {
    if (hasError_) {
        input_ = calc_.hasAns() ? L"ans" : L"";
        justCalculated_ = false;
        hasError_ = false;
        errorMsg_.clear();
    }
    if (justCalculated_) {
        input_ = L"ans";
        justCalculated_ = false;
        hasError_ = false;
    }
    if (!input_.empty() && (input_.back() == L'+' || input_.back() == L'-' || input_.back() == L'*' ||
                            input_.back() == L'/' || input_.back() == L'^')) {
        stripTrailingOperator();
    }
    if (input_.empty()) {
        if (op == L'-') {
            input_.push_back(L'-');
            afterEdit();
        } else {
            afterEdit();
        }
        return;
    }
    if (input_.back() == L'(') {
        if (op == L'-' && canAppend(1)) {
            input_.push_back(L'-');
            afterEdit();
        }
        return;
    }
    if (!canAppend(1)) return;
    input_.push_back(op);
    afterEdit();
}

void App::handleConstant(const std::wstring& token) {
    if (justCalculated_ || hasError_) {
        startFresh(token);
        return;
    }
    wchar_t extra = 0;
    if (!input_.empty() && input_.back() == L'.') extra = L'0';
    if (!canAppend(token.size() + (extra ? 1 : 0))) return;
    if (extra) input_.push_back(extra);
    input_ += token;
    afterEdit();
}

void App::handleFunction(const std::wstring& token) {
    if (hasError_) {
        startFresh(token);
        return;
    }
    if (justCalculated_) {
        applyUnaryToAns(token + L"ans)");
        return;
    }
    const bool dot = !input_.empty() && input_.back() == L'.';
    if (!canAppend(token.size() + (dot ? 1 : 0))) return;
    if (dot) input_.push_back(L'0');
    input_ += token;
    afterEdit();
}

void App::handlePostfix(const std::wstring& token) {
    if (hasError_) return;
    if (justCalculated_) {
        applyUnaryToAns(L"ans" + token);
        return;
    }
    if (input_.empty()) return;
    const wchar_t last = input_.back();
    bool isValue = (last >= L'0' && last <= L'9') || last == L')' || last == L'.' || last == L'\u03C0' || last == L'!' ||
                   last == L'\u00B2' || last == L'\u00B3';
    if (!isValue && input_.size() >= 3 && input_.compare(input_.size() - 3, 3, L"ans") == 0) isValue = true;
    if (!isValue) return;
    if (!canAppend(token.size())) return;
    input_ += token;
    afterEdit();
}

void App::handleOpenParen() {
    if (justCalculated_ || hasError_) {
        startFresh(L"(");
        return;
    }
    static const wchar_t* functionOpeners[] = {L"sin(", L"cos(", L"tan(", L"\u221A(", L"\u221B("};
    for (const wchar_t* opener : functionOpeners) {
        const std::wstring token(opener);
        if (input_.size() >= token.size() && input_.compare(input_.size() - token.size(), token.size(), token) == 0) {
            return;
        }
    }
    const std::wstring add = (!input_.empty() && input_.back() == L'.') ? L"0(" : L"(";
    if (!canAppend(add.size())) return;
    input_ += add;
    afterEdit();
}

void App::handleCloseParen() {
    if (justCalculated_ || hasError_ || input_.empty()) return;
    int depth = 0;
    for (wchar_t c : input_) {
        if (c == L'(') ++depth;
        else if (c == L')') --depth;
    }
    if (depth <= 0) return;
    const wchar_t last = input_.back();
    if (last == L'+' || last == L'-' || last == L'*' || last == L'/' || last == L'^' || last == L'(' || last == L'.') return;
    if (!canAppend(1)) return;
    input_.push_back(L')');
    afterEdit();
}

void App::handleReciprocal() {
    if (hasError_) {
        startFresh(L"1/(");
        return;
    }
    if (justCalculated_) {
        applyUnaryToAns(L"1/(ans)");
        return;
    }
    if (input_.empty() || input_.back() == L'+' || input_.back() == L'-' || input_.back() == L'*' || input_.back() == L'/' ||
        input_.back() == L'^' || input_.back() == L'(') {
        if (!canAppend(3)) return;
        input_ += L"1/(";
        afterEdit();
        return;
    }
    const std::wstring cand = L"1/(" + input_ + L")";
    if (cand.size() > kMaxInput) {
        toast(L"表达式过长（上限 5000 字符）");
        return;
    }
    input_ = cand;
    justCalculated_ = false;
    afterEdit();
}

void App::handlePlusMinus() {
    if (hasError_) {
        startFresh(L"-");
        return;
    }
    if (justCalculated_) {
        applyUnaryToAns(L"-ans");
        return;
    }
    if (input_.empty()) {
        input_ = L"-";
        afterEdit();
        return;
    }

    const size_t n = input_.size();
    size_t i = n;
    while (i > 0 && (input_[i - 1] == L'!' || input_[i - 1] == L'\u00B2' || input_[i - 1] == L'\u00B3')) --i;
    if (i == 0) return;

    size_t baseStart = std::wstring::npos;
    const wchar_t last = input_[i - 1];
    if (last == L')') {
        int depth = 0;
        size_t j = i;
        bool found = false;
        while (j > 0) {
            const wchar_t c = input_[j - 1];
            if (c == L')') {
                ++depth;
            } else if (c == L'(') {
                --depth;
                if (depth == 0) {
                    baseStart = j - 1;
                    found = true;
                    break;
                }
            }
            --j;
        }
        if (!found) return;
        size_t k = baseStart;
        if (k > 0 && (input_[k - 1] == L'\u221A' || input_[k - 1] == L'\u221B')) {
            --k;
        } else {
            size_t wordStart = baseStart;
            while (wordStart > 0 && ((input_[wordStart - 1] >= L'a' && input_[wordStart - 1] <= L'z') ||
                                     (input_[wordStart - 1] >= L'A' && input_[wordStart - 1] <= L'Z'))) {
                --wordStart;
            }
            const std::wstring word = input_.substr(wordStart, baseStart - wordStart);
            if (word == L"sin" || word == L"cos" || word == L"tan" || word == L"sqrt" || word == L"cbrt") k = wordStart;
        }
        baseStart = k;
    } else if ((last >= L'0' && last <= L'9') || last == L'.') {
        size_t j = i;
        while (j > 0 && ((input_[j - 1] >= L'0' && input_[j - 1] <= L'9') || input_[j - 1] == L'.')) --j;
        baseStart = j;
    } else if (last == L'\u03C0') {
        baseStart = i - 1;
    } else if (i >= 3 && input_.compare(i - 3, 3, L"ans") == 0) {
        baseStart = i - 3;
    } else {
        if (!canAppend(1)) return;
        input_.push_back(L'-');
        afterEdit();
        return;
    }

    bool unaryBefore = false;
    if (baseStart > 0 && input_[baseStart - 1] == L'-') {
        if (baseStart - 1 == 0) {
            unaryBefore = true;
        } else {
            const wchar_t p = input_[baseStart - 2];
            if (p == L'+' || p == L'-' || p == L'*' || p == L'/' || p == L'^' || p == L'(') unaryBefore = true;
        }
    }
    if (unaryBefore) {
        input_.erase(baseStart - 1, 1);
        afterEdit();
        return;
    }

    bool implicitPrev = false;
    if (baseStart > 0) {
        const wchar_t p = input_[baseStart - 1];
        if ((p >= L'0' && p <= L'9') || p == L')' || p == L'\u03C0' || p == L'!' || p == L'\u00B2' || p == L'\u00B3' ||
            p == L'.') {
            implicitPrev = true;
        } else if (baseStart >= 3 && input_.compare(baseStart - 3, 3, L"ans") == 0) {
            implicitPrev = true;
        }
    }
    if (implicitPrev) {
        const std::wstring cand =
            input_.substr(0, baseStart) + L"*(-" + input_.substr(baseStart, i - baseStart) + L")" + input_.substr(i);
        if (cand.size() > kMaxInput) {
            toast(L"表达式过长（上限 5000 字符）");
            return;
        }
        input_ = cand;
    } else {
        if (!canAppend(1)) return;
        input_.insert(input_.begin() + static_cast<std::ptrdiff_t>(baseStart), L'-');
    }
    afterEdit();
}

void App::handleBackspace() {
    if (justCalculated_ || input_.empty()) return;
    static const wchar_t* suffixes[] = {L"sin(", L"cos(", L"tan(", L"sqrt(", L"cbrt(", L"ans", L"\u221A(", L"\u221B("};
    bool removed = false;
    for (const wchar_t* suffix : suffixes) {
        const std::wstring s(suffix);
        if (input_.size() >= s.size() && input_.compare(input_.size() - s.size(), s.size(), s) == 0) {
            input_.erase(input_.size() - s.size());
            removed = true;
            break;
        }
    }
    if (!removed) input_.pop_back();
    hasError_ = false;
    errorMsg_.clear();
    justCalculated_ = false;
    updatePreview();
    ensureTimer();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::handleClear() {
    input_.clear();
    justCalculated_ = false;
    hasError_ = false;
    errorMsg_.clear();
    pending_ = false;
    pendingHeavy_ = false;
    resultValid_ = true;
    resetInitialView();
    wrapDirty_ = true;
    displayScroll_ = 0;
    ensureTimer();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::handleDegrees() {
    calc_.toggleDegrees();
    if (hasError_ || (!justCalculated_ && !input_.empty())) {
        updatePreview();
    }
    ensureTimer();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::activate(const std::wstring& id) {
    if (id.size() == 1 && id[0] >= L'0' && id[0] <= L'9') {
        handleDigit(id[0]);
        return;
    }
    if (id == L".") return handleDot();
    if (id == L"+") return handleBinaryOperator(L'+');
    if (id == L"-") return handleBinaryOperator(L'-');
    if (id == L"*") return handleBinaryOperator(L'*');
    if (id == L"/") return handleBinaryOperator(L'/');
    if (id == L"^") return handleBinaryOperator(L'^');
    if (id == L"pi") return handleConstant(L"\u03C0");
    if (id == L"ans") {
        if (calc_.hasAns()) handleConstant(L"ans");
        return;
    }
    if (id == L"(") return handleOpenParen();
    if (id == L")") return handleCloseParen();
    if (id == L"sq") return handlePostfix(L"\u00B2");
    if (id == L"cube") return handlePostfix(L"\u00B3");
    if (id == L"!") return handlePostfix(L"!");
    if (id == L"sin") return handleFunction(L"sin(");
    if (id == L"cos") return handleFunction(L"cos(");
    if (id == L"tan") return handleFunction(L"tan(");
    if (id == L"sqrt") return handleFunction(L"\u221A(");
    if (id == L"cbrt") return handleFunction(L"\u221B(");
    if (id == L"recip") return handleReciprocal();
    if (id == L"pm") return handlePlusMinus();
    if (id == L"deg") return handleDegrees();
    if (id == L"AC") return handleClear();
    if (id == L"BKSP") return handleBackspace();
    if (id == L"=") {
        commitEquals();
        ensureTimer();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
}

// ---------------------------------------------------------------------------------------
// Clipboard
// ---------------------------------------------------------------------------------------

void App::copyResult() {
    if (!resultValid_ || hasError_ || pending_) return;
    setClipboardText(view_.plain);
    toast(L"已复制结果到剪贴板");
}

std::wstring App::readClipboardText() {
    if (!OpenClipboard(hwnd_)) return std::wstring();
    std::wstring result;
    HANDLE handle = GetClipboardData(CF_UNICODETEXT);
    if (handle) {
        const auto* data = static_cast<const wchar_t*>(GlobalLock(handle));
        if (data) {
            result = data;
            GlobalUnlock(handle);
        }
    }
    CloseClipboard();
    return result;
}

void App::setClipboardText(const std::wstring& text) {
    if (!OpenClipboard(hwnd_)) return;
    EmptyClipboard();
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (mem) {
        void* dst = GlobalLock(mem);
        if (dst) {
            memcpy(dst, text.c_str(), bytes);
            GlobalUnlock(mem);
            if (!SetClipboardData(CF_UNICODETEXT, mem)) GlobalFree(mem);
        } else {
            GlobalFree(mem);
        }
    }
    CloseClipboard();
}

void App::pasteClipboard() {
    const std::wstring raw = readClipboardText();
    std::wstring clean = sanitizePasted(raw);
    if (clean.empty()) {
        toast(L"剪贴板中没有可用的表达式");
        return;
    }
    bool truncated = false;
    if (justCalculated_ || input_.empty()) {
        if (clean.size() > kMaxInput) {
            clean.resize(kMaxInput);
            truncated = true;
        }
        input_ = clean;
    } else {
        const size_t room = kMaxInput > input_.size() ? kMaxInput - input_.size() : 0;
        if (clean.size() > room) {
            clean.resize(room);
            truncated = true;
        }
        input_ += clean;
    }
    justCalculated_ = false;
    hasError_ = false;
    errorMsg_.clear();
    updatePreview();
    toast(truncated ? L"已粘贴（超出 5000 字符的部分已截断）" : L"已粘贴剪贴板内容");
}

// ---------------------------------------------------------------------------------------
// History
// ---------------------------------------------------------------------------------------

void App::recalcHistoryMetrics() {
    const float contentH = history_.empty() ? 0.0f : static_cast<float>(history_.size()) * kHistStep - kHistGap;
    histMaxScroll_ = std::max(0.0f, contentH - histView_.Height);
    historyScroll_ = std::clamp(historyScroll_, 0.0f, histMaxScroll_);
    if (histMaxScroll_ <= 0.01f) {
        histScrollable_ = false;
        histThumb_ = RectF();
        historyScroll_ = 0.0f;
        return;
    }
    histScrollable_ = true;
    const float trackY = histView_.Y + 2.0f;
    const float trackH = histView_.Height - 4.0f;
    const float thumbH = std::max(26.0f, trackH * histView_.Height / contentH);
    const float thumbY = trackY + (trackH - thumbH) * (historyScroll_ / histMaxScroll_);
    histThumb_ = RectF(histTrackX_, thumbY, 3.5f, thumbH);
}

int App::hitHistoryIndex(const PointF& p) const {
    if (!contains(histView_, p)) return -1;
    const float rel = p.Y - histView_.Y + historyScroll_;
    if (rel < 0.0f) return -1;
    const int idx = static_cast<int>(rel / kHistStep);
    if (idx < 0 || idx >= static_cast<int>(history_.size())) return -1;
    const float within = rel - static_cast<float>(idx) * kHistStep;
    if (within > kHistItemH) return -1;
    return idx;
}

void App::addHistory(const std::wstring& expr, const EvalResult& r) {
    HistoryEntry e;
    e.time = localTimeHM();
    e.exprShort = shortenMiddle(expr, 64);
    e.resultShort = shortenMiddle(r.display, 48);
    e.plain = r.plain;
    e.status = r.status;
    e.approx = r.approx;
    e.scientific = r.scientific;
    e.hasValue = true;
    e.value = r.value;
    e.full = r;
    history_.insert(history_.begin(), std::move(e));
    if (history_.size() > kMaxHistory) history_.resize(kMaxHistory);
    historyScroll_ = 0.0f;
    hoverHist_ = -1;
    histPressedIdx_ = -1;
    recalcHistoryMetrics();
    saveHistory();
}

void App::reuseHistory(int index) {
    if (index < 0 || index >= static_cast<int>(history_.size())) return;
    const HistoryEntry& e = history_[index];
    if (e.hasValue) {
        calc_.setAns(e.value);
        input_ = L"ans";
        justCalculated_ = true;
        hasError_ = false;
        errorMsg_.clear();
        applyValidResult(e.full);
        syncButtons();
        toast(L"已载入历史结果，可继续运算");
    } else {
        if (e.plain.empty()) return;
        input_ = e.plain;
        justCalculated_ = false;
        hasError_ = false;
        errorMsg_.clear();
        updatePreview();
        toast(input_.size() > 120 ? L"已载入历史结果，按 = 重新计算" : L"已载入历史结果");
    }
    ensureTimer();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::clearHistory() {
    if (history_.empty()) return;
    history_.clear();
    historyScroll_ = 0.0f;
    hoverHist_ = -1;
    histPressedIdx_ = -1;
    draggingHist_ = false;
    recalcHistoryMetrics();
    saveHistory();
    toast(L"历史记录已清空");
    refreshHover(mouseLogical_);
}

void App::loadHistory() {
    if (historyLoaded_) return;
    historyLoaded_ = true;
    const std::wstring path = historyFilePath();
    if (path.empty()) return;
    std::string bytes;
    if (!readFileBytes(path, bytes) || bytes.empty()) return;
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEF &&
        static_cast<unsigned char>(bytes[1]) == 0xBB && static_cast<unsigned char>(bytes[2]) == 0xBF) {
        bytes.erase(0, 3);
    }
    const std::wstring text = widenUtf8(bytes);
    size_t start = 0;
    bool first = true;
    while (start <= text.size() && history_.size() < kMaxHistory) {
        size_t end = text.find(L'\n', start);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = text.substr(start, end - start);
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        start = end + 1;
        if (first) {
            first = false;
            if (line != L"PCALC_HISTORY_V1") return;
            continue;
        }
        if (line.empty()) continue;
        std::vector<std::wstring> fields;
        size_t s = 0;
        while (s <= line.size()) {
            size_t t = line.find(L'\t', s);
            if (t == std::wstring::npos) t = line.size();
            fields.push_back(line.substr(s, t - s));
            if (t == line.size()) break;
            s = t + 1;
        }
        if (fields.size() < 7) continue;
        HistoryEntry e;
        e.time = fields[0];
        e.exprShort = fields[1];
        e.resultShort = fields[2];
        e.plain = fields[3];
        e.status = fields[4];
        e.approx = fields[5] == L"1";
        e.scientific = fields[6] == L"1";
        e.hasValue = false;
        history_.push_back(std::move(e));
    }
}

void App::saveHistory() {
    const std::wstring path = historyFilePath();
    if (path.empty()) return;
    std::wstring text = L"PCALC_HISTORY_V1\n";
    for (const HistoryEntry& e : history_) {
        text += oneLineField(e.time);
        text.push_back(L'\t');
        text += oneLineField(e.exprShort);
        text.push_back(L'\t');
        text += oneLineField(e.resultShort);
        text.push_back(L'\t');
        text += oneLineField(e.plain);
        text.push_back(L'\t');
        text += oneLineField(e.status);
        text.push_back(L'\t');
        text += e.approx ? L"1" : L"0";
        text.push_back(L'\t');
        text += e.scientific ? L"1" : L"0";
        text.push_back(L'\n');
    }
    writeFileBytes(path, narrowUtf8(text));
}

// ---------------------------------------------------------------------------------------
// Pointer & immediate hover
// ---------------------------------------------------------------------------------------

PointF App::toLogical(LPARAM lParam) const {
    const float x = static_cast<float>(static_cast<short>(LOWORD(lParam)));
    const float y = static_cast<float>(static_cast<short>(HIWORD(lParam)));
    return PointF(x / scale_, y / scale_);
}

int App::hitButton(const PointF& p) const {
    if (currentPage_ != Page::Calculator) return -1;
    for (size_t i = 0; i < buttons_.size(); ++i) {
        const Button& b = buttons_[i];
        if (b.enabled && contains(b.rect, p)) return static_cast<int>(i);
    }
    return -1;
}

int App::hitControlIndex(const PointF& p) const {
    for (size_t i = 0; i < controls_.size(); ++i) {
        const UiControl& c = controls_[i];
        if (c.enabled && contains(c.rect, p)) return static_cast<int>(i);
    }
    return -1;
}

bool App::hitThumb(const PointF& p) const {
    if (!histScrollable_) return false;
    const RectF r(histThumb_.X - 5.0f, histThumb_.Y - 3.0f, histThumb_.Width + 12.0f, histThumb_.Height + 6.0f);
    return contains(r, p);
}

bool App::hitTrack(const PointF& p) const {
    if (!histScrollable_) return false;
    const RectF r(histTrackX_ - 4.0f, histView_.Y, 12.0f, histView_.Height);
    return contains(r, p);
}

void App::refreshHover(const PointF& p) {
    syncButtons();
    int newBtn = -1;
    int newCtrl = -1;
    ChipId newChip = ChipId::None;
    int newHist = -1;

    if (mouseInside_ && !draggingHist_) {
        if (currentPage_ == Page::Calculator) {
            newBtn = hitButton(p);
            if (newBtn < 0) {
                if (contains(settingsRect_, p)) {
                    newChip = ChipId::Settings;
                } else if (!hasError_ && resultValid_ && !pending_ && contains(copyRect_, p)) {
                    newChip = ChipId::Copy;
                } else if (!hasError_ && contains(modeRect_, p)) {
                    newChip = ChipId::Mode;
                } else if (!history_.empty() && contains(clearRect_, p)) {
                    newChip = ChipId::Clear;
                } else {
                    newHist = hitHistoryIndex(p);
                }
            }
        } else {
            newCtrl = hitControlIndex(p);
        }
    }

    hoverBtn_ = newBtn;
    hoverChip_ = newChip;
    hoverHist_ = newHist;
    hoverControl_ = newCtrl;

    // Hover is applied immediately (no animation lag): the visual state is always in sync
    // with the pointer position on the very next paint.
    for (size_t i = 0; i < buttons_.size(); ++i) {
        Button& b = buttons_[i];
        b.hoverTarget = (static_cast<int>(i) == newBtn) ? 1.0f : 0.0f;
        if (!b.enabled) b.hoverTarget = 0.0f;
        b.hover = b.hoverTarget;
    }
    for (size_t i = 0; i < controls_.size(); ++i) {
        UiControl& c = controls_[i];
        c.hoverTarget = (static_cast<int>(i) == newCtrl) ? 1.0f : 0.0f;
        c.hover = c.hoverTarget;
    }
    copyTarget_ = (newChip == ChipId::Copy) ? 1.0f : 0.0f;
    modeTarget_ = (newChip == ChipId::Mode) ? 1.0f : 0.0f;
    clearTarget_ = (newChip == ChipId::Clear) ? 1.0f : 0.0f;
    settingsTarget_ = (newChip == ChipId::Settings) ? 1.0f : 0.0f;
    copyHover_ = copyTarget_;
    modeHover_ = modeTarget_;
    clearHover_ = clearTarget_;
    settingsHover_ = settingsTarget_;
    ensureTimer();
}

void App::onMouseMove(PointF p, WPARAM buttons) {
    mouseLogical_ = p;
    if (currentPage_ == Page::Calculator && draggingHist_ && (buttons & MK_LBUTTON) && histScrollable_) {
        const float trackY = histView_.Y + 2.0f;
        const float trackH = histView_.Height - 4.0f;
        const float movable = trackH - histThumb_.Height;
        if (movable > 0.5f) {
            const float top = std::clamp(p.Y - dragHistOffset_, trackY, trackY + movable);
            historyScroll_ = (top - trackY) / movable * histMaxScroll_;
            historyScroll_ = std::clamp(historyScroll_, 0.0f, histMaxScroll_);
            recalcHistoryMetrics();
        }
        hoverHist_ = -1;
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    refreshHover(p);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::onLButtonDown(PointF p) {
    SetFocus(hwnd_);
    SetCapture(hwnd_);
    mouseLogical_ = p;
    mouseInside_ = true;

    if (currentPage_ != Page::Calculator) {
        const int c = hitControlIndex(p);
        if (c >= 0) {
            pressedControl_ = c;
            controls_[c].pressed = true;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return;
    }

    histPressedIdx_ = -1;

    if (histScrollable_ && hitThumb(p)) {
        draggingHist_ = true;
        dragHistOffset_ = p.Y - histThumb_.Y;
        hoverHist_ = -1;
        refreshHover(p);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    if (hitTrack(p)) {
        const float trackY = histView_.Y + 2.0f;
        const float trackH = histView_.Height - 4.0f;
        const float movable = trackH - histThumb_.Height;
        if (movable > 0.5f) {
            const float top = std::clamp(p.Y - histThumb_.Height * 0.5f, trackY, trackY + movable);
            historyScroll_ = (top - trackY) / movable * histMaxScroll_;
            recalcHistoryMetrics();
            draggingHist_ = true;
            dragHistOffset_ = p.Y - histThumb_.Y;
            refreshHover(p);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return;
        }
    }

    if (contains(settingsRect_, p)) {
        pressedChip_ = ChipId::Settings;
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (!hasError_ && resultValid_ && !pending_ && contains(copyRect_, p)) {
        pressedChip_ = ChipId::Copy;
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (!hasError_ && contains(modeRect_, p)) {
        pressedChip_ = ChipId::Mode;
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (!history_.empty() && contains(clearRect_, p)) {
        pressedChip_ = ChipId::Clear;
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    const int idx = hitHistoryIndex(p);
    if (idx >= 0) {
        histPressedIdx_ = idx;
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    const int b = hitButton(p);
    if (b >= 0) {
        pressedBtn_ = b;
        buttons_[b].pressed = true;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void App::onLButtonUp(PointF p) {
    if (GetCapture() == hwnd_) ReleaseCapture();
    mouseLogical_ = p;
    draggingHist_ = false;

    if (currentPage_ != Page::Calculator) {
        if (pressedControl_ >= 0) {
            const int id = pressedControl_;
            pressedControl_ = -1;
            controls_[id].pressed = false;
            const bool inside = hitControlIndex(p) == id;
            if (inside) {
                controls_[id].pulse = 1.0f;
                const std::wstring action = controls_[id].id;
                refreshHover(p);
                activateControl(action);
            }
        }
        refreshHover(p);
        ensureTimer();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    if (histPressedIdx_ >= 0) {
        const int idx = histPressedIdx_;
        histPressedIdx_ = -1;
        if (hitHistoryIndex(p) == idx) reuseHistory(idx);
    }

    if (pressedChip_ != ChipId::None) {
        const ChipId which = pressedChip_;
        pressedChip_ = ChipId::None;
        if (which == ChipId::Settings && contains(settingsRect_, p)) {
            refreshHover(p);
            enterPage(Page::Settings);
            return;
        }
        if (which == ChipId::Copy && !hasError_ && resultValid_ && !pending_ && contains(copyRect_, p)) {
            copyResult();
        } else if (which == ChipId::Mode && !hasError_ && contains(modeRect_, p)) {
            handleDegrees();
        } else if (which == ChipId::Clear && !history_.empty() && contains(clearRect_, p)) {
            clearHistory();
        }
    } else if (pressedBtn_ >= 0) {
        const int id = pressedBtn_;
        const bool inside = hitButton(p) == id;
        buttons_[id].pressed = false;
        pressedBtn_ = -1;
        if (inside) {
            buttons_[id].pulse = 1.0f;  // keep a short press flash after release
            const std::wstring action = buttons_[id].id;
            refreshHover(p);
            activate(action);
        }
    }

    refreshHover(p);
    ensureTimer();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::onMouseLeave() {
    mouseInside_ = false;
    if (!draggingHist_ && pressedBtn_ < 0 && pressedChip_ == ChipId::None && pressedControl_ < 0) {
        mouseLogical_ = PointF(-1000.0f, -1000.0f);
        refreshHover(mouseLogical_);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void App::onWheel(int delta, PointF p) {
    if (delta == 0 || currentPage_ != Page::Calculator) return;
    if (contains(dispRect_, p)) {
        if (!hasError_ && !pending_ && view_.display.size() > 50) {
            if (wrapDirty_) {
                HDC dc = GetDC(hwnd_);
                Graphics g(dc);
                g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
                ensureLongWrap(g);
                ReleaseDC(hwnd_, dc);
            }
            const int total = static_cast<int>(longLines_.size());
            const int maxScroll = std::max(0, total - longVisible_);
            displayScroll_ = std::clamp(displayScroll_ + (delta > 0 ? -1 : 1), 0, maxScroll);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    } else if (contains(histRect_, p)) {
        if (histScrollable_ && !draggingHist_) {
            historyScroll_ += delta > 0 ? -76.0f : 76.0f;
            historyScroll_ = std::clamp(historyScroll_, 0.0f, histMaxScroll_);
            recalcHistoryMetrics();
            refreshHover(p);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }
}

// ---------------------------------------------------------------------------------------
// Press-flash animation & toast timer
// ---------------------------------------------------------------------------------------

void App::ensureTimer() {
    bool need = !toast_.empty();
    if (!need) {
        for (const Button& b : buttons_) {
            if (b.pulse > 0.001f) {
                need = true;
                break;
            }
        }
    }
    if (!need) {
        for (const UiControl& c : controls_) {
            if (c.pulse > 0.001f) {
                need = true;
                break;
            }
        }
    }
    if (need && !timerOn_) {
        lastTickMs_ = GetTickCount64();
        SetTimer(hwnd_, kAnimTimer, kAnimIntervalMs, nullptr);
        timerOn_ = true;
    }
}

void App::onAnimTimer() {
    const ULONGLONG now = GetTickCount64();
    const float dt = std::clamp(static_cast<float>(now - lastTickMs_) / 1000.0f, 0.001f, 0.08f);
    lastTickMs_ = now;

    bool active = false;
    const float decay = dt / kPressPulseSeconds;
    for (Button& b : buttons_) {
        if (b.pulse > 0.0f) {
            b.pulse = std::max(0.0f, b.pulse - decay);
            if (b.pulse > 0.001f) active = true;
            else b.pulse = 0.0f;
        }
    }
    for (UiControl& c : controls_) {
        if (c.pulse > 0.0f) {
            c.pulse = std::max(0.0f, c.pulse - decay);
            if (c.pulse > 0.001f) active = true;
            else c.pulse = 0.0f;
        }
    }
    if (!toast_.empty()) {
        if (now >= toastUntil_) {
            toast_.clear();
        } else {
            active = true;
        }
    }
    if (!active && timerOn_) {
        KillTimer(hwnd_, kAnimTimer);
        timerOn_ = false;
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// ---------------------------------------------------------------------------------------
// Window procedure
// ---------------------------------------------------------------------------------------

LRESULT App::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd_, &ps);
            ensureBackbuffer();
            if (back_) {
                Graphics g(back_.get());
                paint(g);
                // Exact 1:1 pixel copy to the window surface. No DPI scaling / resampling, so
                // every glyph and rounded corner stays crisp.
                Graphics screen(hdc);
                screen.SetCompositingMode(CompositingModeSourceCopy);
                screen.SetInterpolationMode(InterpolationModeNearestNeighbor);
                screen.SetPixelOffsetMode(PixelOffsetModeHalf);
                screen.DrawImage(back_.get(), RectF(0.0f, 0.0f, static_cast<float>(pixelW_), static_cast<float>(pixelH_)),
                                 0, 0, pixelW_, pixelH_, UnitPixel);
            }
            EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_SIZE:
            return 0;

        case WM_DPICHANGED: {
            const UINT newDpi = HIWORD(wParam);
            const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
            rebuildForDpi(newDpi != 0 ? newDpi : LOWORD(wParam), suggested);
            return 0;
        }

        case WM_TIMER:
            if (wParam == kAnimTimer) onAnimTimer();
            return 0;

        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tme{};
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd_;
            TrackMouseEvent(&tme);
            mouseInside_ = true;
            onMouseMove(toLogical(lParam), wParam);
            return 0;
        }

        case WM_LBUTTONDOWN:
            onLButtonDown(toLogical(lParam));
            return 0;

        case WM_LBUTTONUP:
            onLButtonUp(toLogical(lParam));
            return 0;

        case WM_MOUSELEAVE:
            onMouseLeave();
            return 0;

        case WM_MOUSEWHEEL: {
            POINT pt{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
            ScreenToClient(hwnd_, &pt);
            const PointF p(static_cast<float>(pt.x) / scale_, static_cast<float>(pt.y) / scale_);
            onWheel(GET_WHEEL_DELTA_WPARAM(wParam), p);
            return 0;
        }

        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                SetCursor(LoadCursorW(nullptr, IDC_ARROW));
                return TRUE;
            }
            break;

        case WM_COPY:
            if (currentPage_ == Page::Calculator) copyResult();
            return 0;

        case WM_PASTE:
            if (currentPage_ == Page::Calculator) pasteClipboard();
            return 0;

        case WM_CHAR: {
            const wchar_t ch = static_cast<wchar_t>(wParam);

            if (currentPage_ == Page::Welcome) {
                if (ch == L'\r' || ch == L' ' || ch == L'=') {
                    pulseControl(L"welcome_enter");
                    activateControl(L"welcome_enter");
                }
                return 0;
            }
            if (currentPage_ == Page::Settings) {
                if (ch == 27) {
                    pulseControl(L"settings_back");
                    activateControl(L"settings_back");
                }
                return 0;
            }

            if (ch == L'\r' || ch == L'=') {
                pulseButton(L"=");
                activate(L"=");
                return 0;
            }
            if (ch == L'\b') {
                pulseButton(L"BKSP");
                activate(L"BKSP");
                return 0;
            }
            if (ch == 27) {  // Esc -> AC
                pulseButton(L"AC");
                activate(L"AC");
                return 0;
            }
            if (ch >= L'0' && ch <= L'9') {
                const std::wstring id(1, ch);
                pulseButton(id);
                activate(id);
                return 0;
            }
            if (isAsciiLetter(ch)) {
                if (ch == L'x' || ch == L'X') {
                    pulseButton(L"*");
                    activate(L"*");
                } else {
                    handleLetter(ch);
                    pulseTypedWord();
                }
                return 0;
            }
            switch (ch) {
                case L'.': pulseButton(L"."); activate(L"."); return 0;
                case L'+': pulseButton(L"+"); activate(L"+"); return 0;
                case L'-': pulseButton(L"-"); activate(L"-"); return 0;
                case L'*': pulseButton(L"*"); activate(L"*"); return 0;
                case L'/': pulseButton(L"/"); activate(L"/"); return 0;
                case L'^': pulseButton(L"^"); activate(L"^"); return 0;
                case L'!': pulseButton(L"!"); activate(L"!"); return 0;
                case L')': pulseButton(L")"); activate(L")"); return 0;
                case L'(': {
                    // An opening parenthesis typed after a function name belongs to that function:
                    // pulse the function key instead of flashing the "(" key as well.
                    std::wstring fn;
                    if (!justCalculated_ && !hasError_) fn = functionButtonBeforeParen(input_);
                    activate(L"(");
                    if (!fn.empty()) pulseButton(fn);
                    else pulseButton(L"(");
                    return 0;
                }
                default:
                    return 0;
            }
        }

        case WM_KEYDOWN: {
            const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (ctrl && currentPage_ == Page::Calculator) {
                if (wParam == 'C') {
                    copyResult();
                    return 0;
                }
                if (wParam == 'V') {
                    pasteClipboard();
                    return 0;
                }
            }
            break;
        }

        case WM_DESTROY:
            if (timerOn_) KillTimer(hwnd_, kAnimTimer);
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

int run(HINSTANCE instance, int showCommand) {
    App app;
    return app.run(instance, showCommand);
}

}  // namespace ui
