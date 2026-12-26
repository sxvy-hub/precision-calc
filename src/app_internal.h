// Precision Calc - shared declarations for the Win32 + GDI+ UI implementation
// SPDX-License-Identifier: MIT
#pragma once

#include "app.h"
#include "engine.h"
#include "theme.h"

#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cwctype>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ui {

using namespace Gdiplus;
using calc::Calculator;
using calc::DigitGrouping;
using calc::EvalResult;
using calc::Value;

// Logical layout (all coordinates are in logical pixels at 1000 x 650).
constexpr float kLogicalW = 1000.0f;
constexpr float kLogicalH = 650.0f;

constexpr float kMargin = 20.0f;
constexpr float kHistW = 292.0f;
constexpr float kGap = 16.0f;
constexpr float kMainW = kLogicalW - 2 * kMargin - kHistW - kGap;  // 652
constexpr float kDispH = 156.0f;
constexpr float kDispGap = 14.0f;
constexpr float kKeypadY = kMargin + kDispH + kDispGap;             // 190
constexpr float kKeypadH = kLogicalH - kMargin - kKeypadY;          // 440
constexpr int kCols = 5;
constexpr int kRows = 7;
constexpr float kKeyGap = 8.0f;
constexpr float kKeyW = (kMainW - (kCols - 1) * kKeyGap) / kCols;   // 124
constexpr float kKeyH = (kKeypadH - (kRows - 1) * kKeyGap) / kRows; // 56

constexpr float kHistX = kMargin + kMainW + kGap;                   // 688
constexpr float kHistItemH = 76.0f;
constexpr float kHistGap = 8.0f;
constexpr float kHistStep = kHistItemH + kHistGap;                  // 84
constexpr size_t kMaxHistory = 80;
constexpr size_t kMaxInput = 5000;
constexpr int kLongVisibleLines = 4;
constexpr float kLongLineH = 19.2f;
constexpr size_t kLongLargeMaxChars = 150;
constexpr float kLongLargeLineH = 23.8f;
constexpr int kLongLargeVisible = 3;
constexpr UINT_PTR kAnimTimer = 1;
constexpr UINT kAnimIntervalMs = 15;
constexpr float kPressPulseSeconds = 0.17f;

enum class Page { Welcome, Calculator, Settings };
enum class ThemeMode { Dark, Light };
enum class BtnKind { Digit, Operator, Sci, Equals, Action, Constant };
enum class ChipId { None, Copy, Mode, Clear, Settings };

struct Button {
    std::wstring id;
    std::wstring label;
    Gdiplus::RectF rect;
    BtnKind kind = BtnKind::Sci;
    const Gdiplus::Font* font = nullptr;
    bool enabled = true;
    bool pressed = false;
    float hover = 0.0f;
    float hoverTarget = 0.0f;
    float pulse = 0.0f;  // keyboard / click press-flash, 1 -> 0
};

// Clickable controls on the welcome and settings pages.
struct UiControl {
    std::wstring id;
    Gdiplus::RectF rect;
    bool enabled = true;
    bool pressed = false;
    float hover = 0.0f;
    float hoverTarget = 0.0f;
    float pulse = 0.0f;
};

struct HistoryEntry {
    std::wstring time;
    std::wstring exprShort;
    std::wstring resultShort;
    std::wstring plain;
    std::wstring status;
    bool approx = false;
    bool scientific = false;
    bool hasValue = false;
    calc::Value value;
    calc::EvalResult full;  // valid when hasValue == true
};

struct Palette {
    Gdiplus::Color top;
    Gdiplus::Color bottom;
    Gdiplus::Color border;
    Gdiplus::Color text;
    Gdiplus::Color shadow;
};

class App {
public:
    int run(HINSTANCE instance, int showCommand);

private:
    static LRESULT CALLBACK wndProcThunk(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        App* app = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            app = static_cast<App*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
            app->hwnd_ = hwnd;
        } else {
            app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        return app ? app->handleMessage(msg, wParam, lParam) : DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    // setup / DPI / theme / settings
    void applyTitleBarTheme();
    bool initGraphics();
    Font* addFont(std::initializer_list<const wchar_t*> families, float logicalPx, int style);
    void buildButtons();
    void computeGeometry();
    void rebuildForDpi(UINT newDpi, const RECT* suggested);
    void buildBackground();
    void applyThemeMode(ThemeMode mode, bool persist);
    void applyGrouping(DigitGrouping grouping, bool persist);
    void refreshGroupingDisplays();
    void loadSettings();
    void saveSettings();
    std::wstring settingsFilePath();

    float sx(float logical) const { return logical * scale_; }
    float sy(float logical) const { return logical * scale_; }
    RectF sr(const RectF& r) const { return RectF(r.X * scale_, r.Y * scale_, r.Width * scale_, r.Height * scale_); }
    float lineW(float logical = 1.0f) const { return std::max(1.0f, logical * scale_); }

    // pages & page controls
    void enterPage(Page page);
    void buildControls(Page page);
    UiControl* findControl(const std::wstring& id);
    const UiControl* findControl(const std::wstring& id) const;
    void activateControl(const std::wstring& id);
    void pulseControl(const std::wstring& id);

    // state handling
    void syncButtons();
    Button* findButton(const std::wstring& id);
    void applyValidResult(const EvalResult& r);
    void resetInitialView();
    void setPending(bool heavy);
    bool shouldSkipPreview() const;
    void updatePreview();
    void commitEquals();
    void afterEdit();
    void startFresh(const std::wstring& seed);
    void applyUnaryToAns(const std::wstring& expression);
    bool canAppend(size_t extra);
    void toast(const std::wstring& message);

    // input actions
    void activate(const std::wstring& id);
    void handleDigit(wchar_t d);
    void handleLetter(wchar_t letter);
    void handleDot();
    void handleBinaryOperator(wchar_t op);
    void stripTrailingOperator();
    void handleConstant(const std::wstring& token);
    void handleFunction(const std::wstring& token);
    void handlePostfix(const std::wstring& token);
    void handleOpenParen();
    void handleCloseParen();
    void handleReciprocal();
    void handlePlusMinus();
    void handleBackspace();
    void handleClear();
    void handleDegrees();
    void pulseButton(const std::wstring& id);
    void pulseTypedWord();

    // history
    void recalcHistoryMetrics();
    int hitHistoryIndex(const PointF& p) const;
    void addHistory(const std::wstring& expr, const EvalResult& r);
    void reuseHistory(int index);
    void clearHistory();
    void loadHistory();
    void saveHistory();
    std::wstring historyFilePath();

    // clipboard
    void copyResult();
    void pasteClipboard();
    std::wstring readClipboardText();
    void setClipboardText(const std::wstring& text);

    // pointer & hover
    PointF toLogical(LPARAM lParam) const;
    int hitButton(const PointF& p) const;
    int hitControlIndex(const PointF& p) const;
    bool hitThumb(const PointF& p) const;
    bool hitTrack(const PointF& p) const;
    void refreshHover(const PointF& p);
    void onMouseMove(PointF p, WPARAM buttons);
    void onLButtonDown(PointF p);
    void onLButtonUp(PointF p);
    void onMouseLeave();
    void onWheel(int delta, PointF p);

    // animation (press flash + toast expiry)
    void ensureTimer();
    void onAnimTimer();

    // painting (app_paint.cpp)
    void ensureBackbuffer();
    void paint(Graphics& g);
    void drawDisplay(Graphics& g);
    void drawHistory(Graphics& g);
    void drawButtons(Graphics& g);
    void drawWelcome(Graphics& g);
    void drawSettings(Graphics& g);
    void drawActionButton(Graphics& g, const std::wstring& controlId, const RectF& logicalRect, const std::wstring& label,
                          const Font& font, int style);
    void ensureLongWrap(Graphics& g);
    void drawChip(Graphics& g, const RectF& logicalRect, const std::wstring& label, const Font& font, Color bg, Color border,
                  Color text, bool enabled, bool pressed);
    Palette paletteFor(const Button& b) const;

private:
    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    float scale_ = 1.0f;
    int pixelW_ = 0;
    int pixelH_ = 0;

    // theme
    Theme theme_{};
    ThemeMode themeMode_ = ThemeMode::Dark;
    DigitGrouping groupingMode_ = DigitGrouping::None;

    // GDI+ resources
    std::vector<std::unique_ptr<Font>> fonts_;
    Font* fUi11_ = nullptr;
    Font* fUi11b_ = nullptr;
    Font* fUi12_ = nullptr;
    Font* fUi12b_ = nullptr;
    Font* fUi13_ = nullptr;
    Font* fUi14b_ = nullptr;
    Font* fUi15b_ = nullptr;
    Font* fUi17b_ = nullptr;
    Font* fChip_ = nullptr;
    Font* fChipNum_ = nullptr;
    Font* fExpr_ = nullptr;
    Font* fRes38_ = nullptr;
    Font* fRes30_ = nullptr;
    Font* fRes23_ = nullptr;
    Font* fResErr_ = nullptr;
    Font* fResLong_ = nullptr;
    Font* fResLongLarge_ = nullptr;
    Font* fHistRes_ = nullptr;
    Font* fHistExpr_ = nullptr;
    Font* fHistStatus_ = nullptr;
    Font* fBtnDigit_ = nullptr;
    Font* fBtnOp_ = nullptr;
    Font* fBtnEq_ = nullptr;
    Font* fBtnSci_ = nullptr;
    Font* fBtnSciBold_ = nullptr;
    Font* fBtnRoot_ = nullptr;
    Font* fBtnParen_ = nullptr;
    Font* fBtnDeg_ = nullptr;
    Font* fBtnAction_ = nullptr;
    Font* fBtnBack_ = nullptr;
    Font* fBtnPi_ = nullptr;
    Font* fBtnPm_ = nullptr;
    // welcome / settings fonts
    Font* fPageKicker_ = nullptr;
    Font* fPageLead_ = nullptr;
    Font* fPageSub_ = nullptr;
    Font* fFeatureTitle_ = nullptr;
    Font* fFeatureDesc_ = nullptr;
    Font* fFeatureIcon_ = nullptr;
    Font* fNoteTitle_ = nullptr;
    Font* fNoteText_ = nullptr;
    Font* fBtnPrimary_ = nullptr;
    Font* fBtnSecondary_ = nullptr;
    Font* fSettingsTitle_ = nullptr;
    Font* fSectionTitle_ = nullptr;
    Font* fSectionSub_ = nullptr;
    Font* fOptionTitle_ = nullptr;
    Font* fOptionDesc_ = nullptr;
    Font* fOptionExample_ = nullptr;
    Font* fSettingsFoot_ = nullptr;
    std::unique_ptr<Bitmap> back_;
    std::unique_ptr<Bitmap> bg_;

    // fixed geometry (logical)
    RectF dispRect_;
    RectF histRect_;
    RectF histView_;
    RectF copyRect_;
    RectF modeRect_;
    RectF settingsRect_;
    RectF clearRect_;
    float histTrackX_ = 0.0f;
    RectF welcomeCardRect_;
    RectF welcomeEnterRect_;
    RectF setBackRect_;
    RectF themeDarkRect_;
    RectF themeLightRect_;
    RectF groupRects_[3];
    RectF reshowRect_;

    std::vector<Button> buttons_;
    int ansIndex_ = -1;
    std::vector<UiControl> controls_;

    // pages / settings
    Page currentPage_ = Page::Calculator;
    bool firstRunDone_ = false;
    bool settingsLoaded_ = false;

    // calculator state
    Calculator calc_;
    std::wstring input_;
    bool justCalculated_ = false;
    bool hasError_ = false;
    bool pending_ = false;
    bool pendingHeavy_ = false;
    bool resultValid_ = true;
    std::wstring errorMsg_;
    EvalResult view_;
    std::wstring toast_;
    ULONGLONG toastUntil_ = 0;
    bool timerOn_ = false;
    ULONGLONG lastTickMs_ = 0;

    // long-result viewport
    bool wrapDirty_ = true;
    std::vector<std::wstring> longLines_;
    int displayScroll_ = 0;
    bool longScrollable_ = false;
    bool longLarge_ = false;
    int longVisible_ = kLongVisibleLines;
    float longLineH_ = kLongLineH;

    // history state
    std::vector<HistoryEntry> history_;
    float historyScroll_ = 0.0f;
    float histMaxScroll_ = 0.0f;
    bool histScrollable_ = false;
    RectF histThumb_;
    int hoverHist_ = -1;
    int histPressedIdx_ = -1;
    bool draggingHist_ = false;
    float dragHistOffset_ = 0.0f;
    bool historyLoaded_ = false;

    // hover / press state
    int hoverBtn_ = -1;
    int pressedBtn_ = -1;
    int hoverControl_ = -1;
    int pressedControl_ = -1;
    ChipId hoverChip_ = ChipId::None;
    ChipId pressedChip_ = ChipId::None;
    float copyHover_ = 0.0f, copyTarget_ = 0.0f;
    float modeHover_ = 0.0f, modeTarget_ = 0.0f;
    float clearHover_ = 0.0f, clearTarget_ = 0.0f;
    float settingsHover_ = 0.0f, settingsTarget_ = 0.0f;
    PointF mouseLogical_{-1000.0f, -1000.0f};
    bool mouseInside_ = false;
};

}  // namespace ui
