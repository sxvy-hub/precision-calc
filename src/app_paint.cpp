// Precision Calc - GDI+ painting: themed calculator, welcome page and settings page
// SPDX-License-Identifier: MIT

#include "app_internal.h"

using namespace Gdiplus;

namespace ui {
namespace {

// ---------------------------------------------------------------------------------------
// Colour & geometry helpers
// ---------------------------------------------------------------------------------------

inline Color hexC(unsigned rgb, int alpha = 255) {
    return Color(static_cast<BYTE>(alpha), static_cast<BYTE>((rgb >> 16) & 0xFF),
                 static_cast<BYTE>((rgb >> 8) & 0xFF), static_cast<BYTE>(rgb & 0xFF));
}

inline Color withAlpha(Color c, int alpha) {
    alpha = std::clamp(alpha, 0, 255);
    return Color(static_cast<BYTE>(alpha), c.GetR(), c.GetG(), c.GetB());
}

inline Color mixC(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto m = [t](int x, int y) { return static_cast<BYTE>(std::lround(x + (y - x) * t)); };
    return Color(m(a.GetA(), b.GetA()), m(a.GetR(), b.GetR()), m(a.GetG(), b.GetG()), m(a.GetB(), b.GetB()));
}

inline Color edgeOf(Color c) { return Color(0, c.GetR(), c.GetG(), c.GetB()); }

void buildRoundRect(GraphicsPath& path, const RectF& r, float radius) {
    const float rad = std::min(radius, std::min(r.Width, r.Height) * 0.5f);
    if (rad <= 0.5f) {
        path.AddRectangle(r);
        return;
    }
    const float d = rad * 2.0f;
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void fillRoundGradient(Graphics& g, const RectF& r, float radius, Color top, Color bottom) {
    GraphicsPath path;
    buildRoundRect(path, r, radius);
    LinearGradientBrush brush(r, top, bottom, LinearGradientModeVertical);
    g.FillPath(&brush, &path);
}

void fillRoundSolid(Graphics& g, const RectF& r, float radius, const Color& color) {
    if (color.GetA() == 0) return;
    GraphicsPath path;
    buildRoundRect(path, r, radius);
    SolidBrush brush(color);
    g.FillPath(&brush, &path);
}

void strokeRound(Graphics& g, const RectF& r, float radius, const Color& color, float width) {
    if (color.GetA() == 0) return;
    GraphicsPath path;
    buildRoundRect(path, r, radius);
    Pen pen(color, width);
    pen.SetLineJoin(LineJoinRound);
    g.DrawPath(&pen, &path);
}

void drawGlow(Graphics& g, float cx, float cy, float rx, float ry, Color center, Color edge) {
    GraphicsPath path;
    path.AddEllipse(cx - rx, cy - ry, rx * 2.0f, ry * 2.0f);
    PathGradientBrush brush(&path);
    brush.SetCenterPoint(PointF(cx, cy));
    brush.SetCenterColor(center);
    Color surround[1] = {edge};
    int count = 1;
    brush.SetSurroundColors(surround, &count);
    g.FillPath(&brush, &path);
}

void drawGlowFade(Graphics& g, float cx, float cy, float rx, float ry, Color center) {
    drawGlow(g, cx, cy, rx, ry, center, edgeOf(center));
}

// ---------------------------------------------------------------------------------------
// Text helpers (tight ink bounds placed relative to a chosen anchor)
// ---------------------------------------------------------------------------------------

RectF inkBox(Graphics& g, const std::wstring& text, const Font& font) {
    RectF box;
    if (text.empty()) return box;
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(fmt.GetFormatFlags() | StringFormatFlagsNoWrap);
    g.MeasureString(text.c_str(), static_cast<INT>(text.size()), &font, PointF(0, 0), &fmt, &box);
    return box;
}

float textWidth(Graphics& g, const std::wstring& text, const Font& font) { return inkBox(g, text, font).Width; }

void drawTextOrigin(Graphics& g, const std::wstring& text, const Font& font, Color color, float x, float y) {
    if (text.empty()) return;
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(fmt.GetFormatFlags() | StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
    SolidBrush brush(color);
    g.DrawString(text.c_str(), static_cast<INT>(text.size()), &font, PointF(x, y), &fmt, &brush);
}

void drawTextRight(Graphics& g, const std::wstring& text, const Font& font, Color color, float rightX, float centerY) {
    if (text.empty()) return;
    const RectF b = inkBox(g, text, font);
    drawTextOrigin(g, text, font, color, rightX - b.X - b.Width, centerY - b.Y - b.Height * 0.5f);
}

void drawTextLeft(Graphics& g, const std::wstring& text, const Font& font, Color color, float leftX, float centerY) {
    if (text.empty()) return;
    const RectF b = inkBox(g, text, font);
    drawTextOrigin(g, text, font, color, leftX - b.X, centerY - b.Y - b.Height * 0.5f);
}

void drawTextCentered(Graphics& g, const std::wstring& text, const Font& font, Color color, const RectF& rect,
                      float dx = 0.0f, float dy = 0.0f) {
    if (text.empty()) return;
    const RectF b = inkBox(g, text, font);
    const float x = rect.X + rect.Width * 0.5f - (b.X + b.Width * 0.5f) + dx;
    const float y = rect.Y + rect.Height * 0.5f - (b.Y + b.Height * 0.5f) + dy;
    drawTextOrigin(g, text, font, color, x, y);
}

// Draws wrapped text (greedy per-character wrap) and returns the next line's top y.
float drawWrappedText(Graphics& g, const std::wstring& text, const Font& font, Color color, float x, float y,
                      float maxW, float lineH) {
    const size_t n = text.size();
    size_t start = 0;
    while (start < n) {
        if (text[start] == L' ') {
            ++start;
            continue;
        }
        size_t best = start;
        size_t end = start + 1;
        while (end <= n) {
            const std::wstring candidate = text.substr(start, end - start);
            if (textWidth(g, candidate, font) <= maxW) {
                best = end;
                if (end == n) break;
                ++end;
            } else {
                break;
            }
        }
        if (best == start) best = std::min(n, start + 1);
        std::wstring line = text.substr(start, best - start);
        while (!line.empty() && line.back() == L' ') line.pop_back();
        if (!line.empty()) {
            drawTextOrigin(g, line, font, color, x, y);
            y += lineH;
        }
        start = best;
    }
    return y;
}

std::wstring elideEnd(Graphics& g, const std::wstring& text, const Font& font, float maxW) {
    if (text.empty() || maxW <= 0.0f) return std::wstring();
    if (textWidth(g, text, font) <= maxW) return text;
    const std::wstring ell = L"\u2026";
    if (textWidth(g, ell, font) > maxW) return std::wstring();
    size_t lo = 0, hi = text.size();
    while (lo < hi) {
        const size_t mid = (lo + hi + 1) / 2;
        const std::wstring cand = text.substr(0, mid) + ell;
        if (textWidth(g, cand, font) <= maxW) lo = mid;
        else hi = mid - 1;
    }
    std::wstring out = text.substr(0, lo);
    while (!out.empty() && out.back() == L' ') out.pop_back();
    return out + ell;
}

std::wstring elideStart(Graphics& g, const std::wstring& text, const Font& font, float maxW) {
    if (text.empty() || maxW <= 0.0f) return std::wstring();
    if (textWidth(g, text, font) <= maxW) return text;
    const std::wstring ell = L"\u2026";
    if (textWidth(g, ell, font) > maxW) return std::wstring();
    size_t lo = 0, hi = text.size();
    while (lo < hi) {
        const size_t mid = (lo + hi + 1) / 2;
        const std::wstring cand = ell + text.substr(text.size() - mid);
        if (textWidth(g, cand, font) <= maxW) lo = mid;
        else hi = mid - 1;
    }
    std::wstring tail = text.substr(text.size() - lo);
    while (!tail.empty() && tail.front() == L' ') tail.erase(tail.begin());
    return ell + tail;
}

std::vector<std::wstring> wrapLongText(const std::wstring& text, size_t maxChars) {
    std::vector<std::wstring> lines;
    maxChars = std::max<size_t>(maxChars, 4);
    const size_t n = text.size();
    size_t pos = 0;
    while (pos < n) {
        while (pos < n && text[pos] == L' ') ++pos;
        if (pos >= n) break;
        const size_t lineStart = pos;
        size_t lineEnd = pos;
        size_t cur = pos;
        while (cur < n) {
            if (text[cur] == L' ') {
                ++cur;
                continue;
            }
            const size_t tokStart = cur;
            while (cur < n && text[cur] != L' ') ++cur;
            size_t tokEnd = cur;
            // Keep a scientific-notation suffix such as "× 10⁵⁵⁶⁵⁷⁰⁸" on one line.
            if (tokEnd - tokStart == 1 && text[tokStart] == L'\u00D7') {
                size_t k = tokEnd;
                while (k < n && text[k] == L' ') ++k;
                if (k < n) {
                    while (k < n && text[k] != L' ') ++k;
                    tokEnd = k;
                    cur = tokEnd;
                }
            }
            if (tokEnd - lineStart <= maxChars) {
                lineEnd = tokEnd;
            } else if (lineEnd == lineStart) {
                lineEnd = std::min(n, lineStart + maxChars);
                break;
            } else {
                break;
            }
        }
        if (lineEnd <= lineStart) lineEnd = std::min(n, lineStart + maxChars);
        lines.push_back(text.substr(lineStart, lineEnd - lineStart));
        pos = lineEnd;
        while (pos < n && text[pos] == L' ') ++pos;
    }
    return lines;
}

// Rounded-square app mark with two orange bars (matches assets/app.ico).
void drawAppGlyph(Graphics& g, const RectF& r, float radius) {
    fillRoundGradient(g, r, radius, hexC(0x254878), hexC(0x0B1930));
    GraphicsPath clip;
    buildRoundRect(clip, r, radius);
    {
        GraphicsState st = g.Save();
        g.SetClip(&clip);
        drawGlowFade(g, r.X + r.Width * 0.82f, r.Y + r.Height * 0.16f, r.Width * 0.58f, r.Height * 0.55f,
                     Color(64, 78, 178, 244));
        drawGlowFade(g, r.X + r.Width * 0.5f, r.Y + r.Height * 0.92f, r.Width * 0.6f, r.Height * 0.45f,
                     Color(42, 255, 128, 86));
        g.Restore(st);
    }
    strokeRound(g, r, radius, hexC(0x5A7CA8, 220), std::max(1.0f, r.Width * 0.018f));
    const float bw = r.Width * 0.48f;
    const float bh = r.Height * 0.086f;
    for (int i = 0; i < 2; ++i) {
        const float by = r.Y + r.Height * (i == 0 ? 0.382f : 0.562f);
        fillRoundGradient(g, RectF(r.X + r.Width * 0.26f, by, bw, bh), bh * 0.5f, hexC(0xFFD28A), hexC(0xFF7D57));
    }
}

// ---------------------------------------------------------------------------------------
// Background
// ---------------------------------------------------------------------------------------

}  // namespace

void App::buildBackground() {
    const int w = std::max(1, pixelW_);
    const int h = std::max(1, pixelH_);
    bg_ = std::make_unique<Bitmap>(w, h, PixelFormat32bppPARGB);
    Graphics g(bg_.get());
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);

    const RectF full(0, 0, static_cast<float>(w), static_cast<float>(h));
    LinearGradientBrush base(full, theme_.bgTop, theme_.bgBottom, LinearGradientModeVertical);
    g.FillRectangle(&base, full);

    drawGlowFade(g, sx(70.0f), sy(-30.0f), sx(540.0f), sy(430.0f), theme_.glow1);
    drawGlowFade(g, sx(985.0f), sy(310.0f), sx(430.0f), sy(430.0f), theme_.glow2);
    drawGlowFade(g, sx(880.0f), sy(680.0f), sx(420.0f), sy(320.0f), theme_.glow3);
    drawGlowFade(g, sx(20.0f), sy(690.0f), sx(380.0f), sy(300.0f), theme_.glow4);
}

void App::ensureBackbuffer() {
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const int w = std::max<int>(1, rc.right - rc.left);
    const int h = std::max<int>(1, rc.bottom - rc.top);
    if (!back_ || w != pixelW_ || h != pixelH_) {
        pixelW_ = w;
        pixelH_ = h;
        back_ = std::make_unique<Bitmap>(w, h, PixelFormat32bppPARGB);
        bg_.reset();
        buildBackground();
    }
}

void App::paint(Graphics& g) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetInterpolationMode(InterpolationModeNearestNeighbor);

    // Exact 1:1 pixel copy: no DPI-based scaling of the cached bitmap.
    g.DrawImage(bg_.get(), RectF(0.0f, 0.0f, static_cast<float>(pixelW_), static_cast<float>(pixelH_)), 0, 0, pixelW_,
                pixelH_, UnitPixel);

    if (currentPage_ == Page::Welcome) {
        drawWelcome(g);
    } else if (currentPage_ == Page::Settings) {
        drawSettings(g);
    } else {
        drawDisplay(g);
        drawHistory(g);
        drawButtons(g);
    }
}

// ---------------------------------------------------------------------------------------
// Calculator: keypad buttons
// ---------------------------------------------------------------------------------------

Palette App::paletteFor(const Button& b) const {
    const Theme& t = theme_;
    const float h = b.enabled ? b.hover : 0.0f;
    const ButtonTheme* bt = &t.digit;
    switch (b.kind) {
        case BtnKind::Digit: bt = &t.digit; break;
        case BtnKind::Operator: bt = &t.op; break;
        case BtnKind::Sci: bt = &t.sci; break;
        case BtnKind::Equals: bt = &t.equals; break;
        case BtnKind::Action: bt = &t.action; break;
        case BtnKind::Constant: bt = &t.constant; break;
    }
    Palette p{};
    p.top = mixC(bt->top, bt->hoverTop, h);
    p.bottom = mixC(bt->bottom, bt->hoverBottom, h);
    p.border = mixC(bt->border, bt->hoverBorder, h);
    p.text = bt->text;
    p.shadow = withAlpha(bt->shadow, std::clamp(bt->shadow.GetA() + static_cast<int>(30.0f * h), 0, 255));

    if (b.id == L"deg") {
        if (calc_.degrees()) {
            p.text = t.degOnText;
            p.border = mixC(p.border, t.degOnBorderTint, 0.55f);
        } else {
            p.text = t.degOffText;
            p.border = mixC(p.border, t.degOffBorderTint, 0.55f);
        }
    }
    if (!b.enabled) {
        p.text = withAlpha(p.text, 82);
        p.border = withAlpha(p.border, 112);
        p.shadow = withAlpha(p.shadow, 26);
    }
    return p;
}

void App::drawButtons(Graphics& g) {
    const Theme& t = theme_;
    for (const Button& b : buttons_) {
        Palette pal = paletteFor(b);
        const float hov = b.enabled ? b.hover : 0.0f;
        const float press = b.enabled ? std::clamp(std::max(b.pressed ? 1.0f : 0.0f, b.pulse), 0.0f, 1.0f) : 0.0f;
        const float offY = -1.3f * hov + 2.4f * press;
        RectF lr = b.rect;
        lr.Y += offY;
        const RectF r = sr(lr);
        const float rad = sx(15.0f);

        // soft shadow, compressed while pressed
        {
            const RectF shadowLr(lr.X, lr.Y + 3.2f + 1.4f * hov - 2.0f * press, lr.Width, lr.Height);
            const RectF shadowR = sr(shadowLr);
            const float inset = sx(1.5f);
            RectF srect(shadowR.X + inset, shadowR.Y + inset * 0.4f, shadowR.Width - inset * 2.0f,
                        shadowR.Height - inset * 0.8f);
            fillRoundSolid(g, srect, rad, withAlpha(pal.shadow, static_cast<int>(pal.shadow.GetA() * (1.0f - 0.55f * press))));
        }

        GraphicsPath path;
        buildRoundRect(path, r, rad);
        LinearGradientBrush brush(r, pal.top, pal.bottom, LinearGradientModeVertical);
        g.FillPath(&brush, &path);

        if (press > 0.0f) {
            fillRoundSolid(g, r, rad, withAlpha(t.pressOverlay, static_cast<int>(t.pressOverlay.GetA() * press)));
        }

        const Color borderColor = mixC(pal.border, t.pressRing, 0.78f * press);
        {
            Pen pen(borderColor, lineW(1.0f + 0.65f * press));
            pen.SetLineJoin(LineJoinRound);
            g.DrawPath(&pen, &path);
        }
        if (press > 0.02f) {
            const float grow = sx(1.0f) * press;
            const RectF halo(r.X - grow, r.Y - grow, r.Width + grow * 2.0f, r.Height + grow * 2.0f);
            strokeRound(g, halo, rad + grow, withAlpha(t.pressRing, static_cast<int>(150.0f * press)), lineW(1.3f));
        }

        // glass-like top gloss (fades while pressed)
        {
            GraphicsState state = g.Save();
            g.SetClip(&path);
            const RectF glossR(r.X, r.Y, r.Width, r.Height * 0.48f);
            const float glossA = (15.0f + 14.0f * hov) * (1.0f - 0.55f * press);
            LinearGradientBrush gloss(glossR, Color(static_cast<int>(glossA), 255, 255, 255),
                                      Color(0, 255, 255, 255), LinearGradientModeVertical);
            g.FillRectangle(&gloss, glossR);
            g.Restore(state);
        }

        std::wstring label = b.label;
        if (b.id == L"deg") label = calc_.degrees() ? L"DEG" : L"RAD";
        const float textOffsetY = 1.1f * press * scale_;
        drawTextCentered(g, label, *b.font, pal.text, r, 0.0f, textOffsetY);
    }
}

void App::drawChip(Graphics& g, const RectF& logicalRect, const std::wstring& label, const Font& font, Color bg, Color border,
                   Color text, bool enabled, bool pressed) {
    RectF lr = logicalRect;
    if (pressed) lr.Y += 1.0f;
    const RectF r = sr(lr);
    const float rad = sx(8.0f);
    if (!enabled) {
        bg = withAlpha(bg, 100);
        border = withAlpha(border, 90);
        text = withAlpha(text, 86);
    }
    fillRoundSolid(g, r, rad, bg);
    strokeRound(g, r, rad, border, lineW(1.0f));
    drawTextCentered(g, label, font, text, r, 0.0f, pressed ? 0.6f * scale_ : 0.0f);
}

// ---------------------------------------------------------------------------------------
// Calculator: display card
// ---------------------------------------------------------------------------------------

void App::ensureLongWrap(Graphics& g) {
    if (!wrapDirty_) return;
    wrapDirty_ = false;
    longLines_.clear();
    const std::wstring& text = view_.display;
    if (hasError_ || pending_ || text.size() <= 50) {
        displayScroll_ = 0;
        longScrollable_ = false;
        longLarge_ = false;
        longVisible_ = kLongVisibleLines;
        longLineH_ = kLongLineH;
        return;
    }
    longLarge_ = text.size() <= kLongLargeMaxChars;
    longVisible_ = longLarge_ ? kLongLargeVisible : kLongVisibleLines;
    longLineH_ = longLarge_ ? kLongLargeLineH : kLongLineH;
    const Font* font = longLarge_ ? fResLongLarge_ : fResLong_;
    const float charW = std::max(1.0f, inkBox(g, L"0", *font).Width);
    const float availW = sx(dispRect_.Width - 40.0f - 12.0f);
    const size_t maxChars = static_cast<size_t>(std::max(8.0f, std::floor(availW / charW)));
    longLines_ = wrapLongText(text, maxChars);
    const int maxScroll = std::max(0, static_cast<int>(longLines_.size()) - longVisible_);
    displayScroll_ = std::clamp(displayScroll_, 0, maxScroll);
    longScrollable_ = maxScroll > 0;
}

void App::drawDisplay(Graphics& g) {
    const Theme& t = theme_;
    const RectF card = sr(dispRect_);
    if (t.cardShadow.GetA() > 0) {
        fillRoundSolid(g, sr(RectF(dispRect_.X, dispRect_.Y + 4.0f, dispRect_.Width, dispRect_.Height)), sx(20.0f),
                       withAlpha(t.cardShadow, t.light ? 78 : t.cardShadow.GetA()));
    }
    fillRoundGradient(g, card, sx(20.0f), t.dispTop, t.dispBottom);

    {
        GraphicsPath clip;
        buildRoundRect(clip, card, sx(20.0f));
        GraphicsState state = g.Save();
        g.SetClip(&clip);
        drawGlowFade(g, card.X + card.Width * 0.94f, card.Y - sy(10.0f), card.Width * 0.30f, sy(150.0f), t.dispGlowBlue);
        drawGlowFade(g, card.X + card.Width * 0.12f, card.Y + card.Height + sy(35.0f), card.Width * 0.32f, sy(100.0f),
                     t.dispGlowWarm);
        g.Restore(state);
    }
    strokeRound(g, card, sx(20.0f), t.dispBorder, lineW(1.0f));

    if (!hasError_ && !pending_ && view_.display.size() > 50) {
        ensureLongWrap(g);
    } else {
        longScrollable_ = false;
    }

    const float left = sx(dispRect_.X);
    const float top = sy(dispRect_.Y);
    const float right = sx(dispRect_.X + dispRect_.Width);

    // ---- status row ----
    std::wstring status;
    Color dotColor;
    Color statusColor;
    if (hasError_) {
        status = errorMsg_;
        dotColor = t.dotError;
        statusColor = t.statusErrorText;
    } else if (!toast_.empty()) {
        status = toast_;
        dotColor = t.dotToast;
        statusColor = t.statusToastText;
    } else if (pending_) {
        status = pendingHeavy_ ? L"表达式较复杂，按 = 计算结果" : L"继续输入…";
        dotColor = t.dotPending;
        statusColor = t.statusPendingText;
    } else {
        status = view_.status;
        dotColor = view_.approx ? t.dotApprox : t.dotExact;
        statusColor = t.statusText;
        if (longScrollable_) status += L" · 滚轮查看";
    }

    const float dotCx = left + sx(23.5f);
    const float dotCy = top + sy(23.0f);
    {
        SolidBrush glow(withAlpha(dotColor, 46));
        g.FillEllipse(&glow, dotCx - sx(6.0f), dotCy - sy(6.0f), sx(12.0f), sy(12.0f));
        SolidBrush dot(dotColor);
        g.FillEllipse(&dot, dotCx - sx(3.2f), dotCy - sy(3.2f), sx(6.4f), sy(6.4f));
    }

    const float statusLeft = left + sx(35.0f);
    const float statusRight = hasError_ ? sx(settingsRect_.X - 8.0f) : sx(modeRect_.X - 8.0f);
    const float statusCenterY = top + sy(23.2f);
    {
        const std::wstring shown = elideEnd(g, status, *fUi12_, statusRight - statusLeft);
        drawTextLeft(g, shown, *fUi12_, statusColor, statusLeft, statusCenterY);
    }

    // ---- top-right chips: [DEG/RAD] [复制] [设置] ----
    // Settings stays reachable even in the error state.
    {
        Color bg = mixC(t.chipBg, t.chipHoverBg, settingsHover_);
        Color bd = mixC(t.chipBorder, t.chipHoverBorder, settingsHover_);
        drawChip(g, settingsRect_, L"设置", *fChip_, bg, bd, t.chipText, true, pressedChip_ == ChipId::Settings);
    }
    if (!hasError_) {
        {
            const bool deg = calc_.degrees();
            Color bg = deg ? mixC(t.modeDegBg, t.modeDegHoverBg, modeHover_)
                           : mixC(t.modeRadBg, t.modeRadHoverBg, modeHover_);
            Color bd = deg ? mixC(t.modeDegBorder, t.modeDegHoverBorder, modeHover_)
                           : mixC(t.modeRadBorder, t.modeRadHoverBorder, modeHover_);
            Color tx = deg ? t.modeDegText : t.modeRadText;
            drawChip(g, modeRect_, deg ? L"DEG" : L"RAD", *fChipNum_, bg, bd, tx, true, pressedChip_ == ChipId::Mode);
        }
        {
            const bool copyOn = resultValid_ && !pending_;
            Color bg = copyOn ? mixC(t.chipBg, t.chipHoverBg, copyHover_) : t.chipDisabledBg;
            Color bd = copyOn ? mixC(t.chipBorder, t.chipHoverBorder, copyHover_) : t.chipDisabledBorder;
            Color tx = copyOn ? t.chipText : t.chipDisabledText;
            const bool justCopied = toast_.rfind(L"已复制", 0) == 0;
            drawChip(g, copyRect_, justCopied ? L"已复制" : L"复制", *fChip_, bg, bd, tx, copyOn,
                     pressedChip_ == ChipId::Copy);
        }
    }

    // ---- expression line ----
    {
        const float exprCenterY = top + sy(52.0f);
        const float exprRight = right - sx(22.0f);
        const float exprMaxW = sx(dispRect_.Width - 44.0f);
        if (input_.empty()) {
            drawTextRight(g, L"输入表达式，例如 sin(30) + √(16)", *fExpr_, t.placeholder, exprRight, exprCenterY);
        } else {
            std::wstring expr = calc::prettyExpression(calc::balanceParentheses(input_));
            if (expr.size() > 220) expr = L"\u2026" + expr.substr(expr.size() - 218);
            const std::wstring shown = elideStart(g, expr, *fExpr_, exprMaxW);
            drawTextRight(g, shown, *fExpr_, t.exprText, exprRight, exprCenterY);
        }
    }

    // ---- result ----
    const float resRight = right - sx(22.0f);
    const float resCenterY = top + sy(106.5f);
    if (hasError_) {
        drawTextRight(g, L"无法计算", *fResErr_, t.errorText, resRight, resCenterY);
        return;
    }
    if (pending_) {
        drawTextRight(g, L"\u2026", *fRes38_, t.pendingText, resRight + sx(4.0f), resCenterY);
        return;
    }

    const std::wstring& result = view_.display;
    if (result.size() <= 20) {
        drawTextRight(g, result, *fRes38_, t.resultText, resRight, resCenterY);
    } else if (result.size() <= 35) {
        drawTextRight(g, result, *fRes30_, t.resultText, resRight, resCenterY);
    } else if (result.size() <= 50) {
        drawTextRight(g, result, *fRes23_, t.resultText, resRight, resCenterY);
    } else {
        ensureLongWrap(g);
        const float lineLeft = left + sx(20.0f);
        const float firstCenterY = top + sy(68.0f + longLineH_ * 0.5f);
        const float lineH = sy(longLineH_);
        const Font* longFont = longLarge_ ? fResLongLarge_ : fResLong_;
        const int total = static_cast<int>(longLines_.size());
        for (int i = 0; i < longVisible_; ++i) {
            const int idx = displayScroll_ + i;
            if (idx >= total) break;
            drawTextLeft(g, longLines_[idx], *longFont, t.resultText, lineLeft, firstCenterY + lineH * static_cast<float>(i));
        }
        if (total > longVisible_) {
            const float trackX = sx(dispRect_.X + dispRect_.Width - 14.5f);
            const float trackY = top + sy(68.5f);
            const float trackW = sx(3.5f);
            const float trackH = sy(75.0f);
            fillRoundSolid(g, RectF(trackX, trackY, trackW, trackH), trackW * 0.5f, t.longScrollTrack);
            const float maxScroll = static_cast<float>(total - longVisible_);
            const float frac = static_cast<float>(displayScroll_) / maxScroll;
            const float thumbH = std::max(sy(14.0f), trackH * static_cast<float>(longVisible_) / static_cast<float>(total));
            const float thumbY = trackY + (trackH - thumbH) * frac;
            fillRoundSolid(g, RectF(trackX, thumbY, trackW, thumbH), trackW * 0.5f, t.longScrollThumb);
        }
    }
}

// ---------------------------------------------------------------------------------------
// Calculator: history panel
// ---------------------------------------------------------------------------------------

void App::drawHistory(Graphics& g) {
    const Theme& t = theme_;
    const RectF panel = sr(histRect_);
    if (t.cardShadow.GetA() > 0) {
        fillRoundSolid(g, sr(RectF(histRect_.X, histRect_.Y + 4.0f, histRect_.Width, histRect_.Height)), sx(20.0f),
                       withAlpha(t.cardShadow, t.light ? 78 : t.cardShadow.GetA()));
    }
    fillRoundGradient(g, panel, sx(20.0f), t.histTop, t.histBottom);
    strokeRound(g, panel, sx(20.0f), t.histBorder, lineW(1.0f));

    const float px = sx(histRect_.X);
    const float py = sy(histRect_.Y);
    const float pr = sx(histRect_.X + histRect_.Width);

    // header
    const float titleLeft = px + sx(18.0f);
    const float titleCenterY = py + sy(27.0f);
    drawTextLeft(g, L"历史记录", *fUi17b_, t.textStrong, titleLeft, titleCenterY);
    const float titleW = textWidth(g, L"历史记录", *fUi17b_);

    // count pill
    {
        const std::wstring countText = std::to_wstring(history_.size());
        const float tw = textWidth(g, countText, *fChipNum_);
        const float pillW = std::max(sx(24.0f), tw + sx(14.0f));
        RectF pill(titleLeft + titleW + sx(9.0f), py + sy(17.0f), pillW, sy(20.0f));
        fillRoundSolid(g, pill, pill.Height * 0.5f, history_.empty() ? t.histCountEmptyBg : t.histCountBg);
        drawTextCentered(g, countText, *fChipNum_, history_.empty() ? t.histCountEmptyText : t.histCountText, pill);
    }

    // clear chip
    {
        const bool on = !history_.empty();
        Color bg = on ? mixC(t.histClearBg, t.histClearHoverBg, clearHover_) : t.chipDisabledBg;
        Color bd = on ? mixC(t.histClearBorder, t.histClearHoverBorder, clearHover_) : t.chipDisabledBorder;
        Color tx = on ? t.histClearText : t.chipDisabledText;
        drawChip(g, clearRect_, L"清空", *fChip_, bg, bd, tx, on, pressedChip_ == ChipId::Clear);
    }

    // divider
    {
        SolidBrush line(t.histDivider);
        g.FillRectangle(&line, px + sx(14.0f), py + sy(53.0f), (pr - px) - sx(28.0f), std::max(1.0f, sy(1.0f)));
    }

    const RectF viewPx = sr(histView_);
    const float cx = viewPx.X + viewPx.Width * 0.5f;

    if (history_.empty()) {
        const float cy = viewPx.Y + sy(176.0f);
        drawGlowFade(g, cx, cy, sx(90.0f), sx(90.0f), t.histEmptyGlow);
        SolidBrush circleFill(t.histEmptyCircle);
        g.FillEllipse(&circleFill, cx - sx(31.0f), cy - sy(31.0f), sx(62.0f), sy(62.0f));
        Pen ring(t.histEmptyRing, lineW(1.6f));
        g.DrawEllipse(&ring, cx - sx(31.0f), cy - sy(31.0f), sx(62.0f), sy(62.0f));
        Pen hand(t.histEmptyHand, sx(2.4f));
        hand.SetStartCap(LineCapRound);
        hand.SetEndCap(LineCapRound);
        g.DrawLine(&hand, cx, cy, cx, cy - sy(15.0f));
        g.DrawLine(&hand, cx, cy, cx + sx(10.5f), cy + sy(5.5f));
        SolidBrush dot(t.histEmptyDot);
        g.FillEllipse(&dot, cx - sx(2.6f), cy - sy(2.6f), sx(5.2f), sy(5.2f));

        drawTextCentered(g, L"还没有计算记录", *fUi15b_, t.histEmptyTitle,
                         RectF(viewPx.X, viewPx.Y + sy(237.0f), viewPx.Width, sy(26.0f)));
        drawTextCentered(g, L"完成计算后，结果会自动保存在这里", *fUi12_, t.histEmptyText,
                         RectF(viewPx.X, viewPx.Y + sy(277.0f), viewPx.Width, sy(22.0f)));
        drawTextCentered(g, L"单击记录即可复用结果", *fUi12_, t.histEmptyText,
                         RectF(viewPx.X, viewPx.Y + sy(300.0f), viewPx.Width, sy(22.0f)));
    } else {
        GraphicsState state = g.Save();
        g.SetClip(viewPx);
        const int n = static_cast<int>(history_.size());
        const float step = sy(kHistStep);
        const float itemH = sy(kHistItemH);
        const float scroll = sy(historyScroll_);
        for (int idx = 0; idx < n; ++idx) {
            const float itemTop = viewPx.Y + static_cast<float>(idx) * step - scroll;
            if (itemTop > viewPx.Y + viewPx.Height) break;
            if (itemTop + itemH < viewPx.Y) continue;
            const HistoryEntry& e = history_[idx];
            const bool hovered = (idx == hoverHist_) && !draggingHist_;
            const bool pressed = (idx == histPressedIdx_);
            const float hover = hovered ? 1.0f : 0.0f;
            RectF r(viewPx.X, itemTop + (pressed ? sy(1.0f) : 0.0f), viewPx.Width, itemH);
            const float rad = sx(13.0f);

            fillRoundGradient(g, r, rad, mixC(t.histItemTop, t.histItemHoverTop, hover),
                              mixC(t.histItemBottom, t.histItemHoverBottom, hover));
            if (pressed) fillRoundSolid(g, r, rad, t.histPressOverlay);
            strokeRound(g, r, rad, mixC(t.histItemBorder, t.histItemHoverBorder, hover), lineW(1.0f));

            const float padX = sx(12.5f);
            const float exprCenterY = r.Y + sy(19.0f);
            const float resultCenterY = r.Y + sy(42.0f);
            const float statusCenterY = r.Y + sy(61.5f);

            const std::wstring timeShown = elideEnd(g, e.time, *fUi11_, sx(40.0f));
            const float timeW = textWidth(g, timeShown, *fUi11_);
            drawTextRight(g, timeShown, *fUi11_, t.histTime, r.X + r.Width - padX, exprCenterY);

            const float exprMaxW = r.Width - padX * 2.0f - timeW - sx(8.0f);
            const std::wstring exprShown = elideEnd(g, e.exprShort, *fHistExpr_, exprMaxW);
            drawTextLeft(g, exprShown, *fHistExpr_, hover > 0.5f ? t.histExprHover : t.histExpr, r.X + padX, exprCenterY);

            float valueLeft = r.X + padX;
            if (e.approx) {
                drawTextLeft(g, L"\u2248", *fHistRes_, t.histApprox, valueLeft, resultCenterY);
                valueLeft += textWidth(g, L"\u2248", *fHistRes_) + sx(5.0f);
            }
            const float resMaxW = r.X + r.Width - padX - valueLeft;
            const std::wstring resShown = elideEnd(g, e.resultShort, *fHistRes_, resMaxW);
            drawTextLeft(g, resShown, *fHistRes_, t.histResult, valueLeft, resultCenterY);

            const float statusMaxW = r.Width - padX * 2.0f;
            const std::wstring statusShown = elideEnd(g, e.status, *fHistStatus_, statusMaxW);
            drawTextLeft(g, statusShown, *fHistStatus_, t.histStatus, r.X + padX, statusCenterY);
        }
        g.Restore(state);

        if (histScrollable_) {
            const float barX = sx(histTrackX_);
            const float barY = viewPx.Y + sy(2.0f);
            const float barH = sx(histView_.Height - 4.0f);
            const float barW = sx(3.5f);
            fillRoundSolid(g, RectF(barX, barY, barW, barH), barW * 0.5f, t.histScrollTrack);
            const RectF thumb = sr(histThumb_);
            Color thumbColor = draggingHist_ ? t.histScrollThumbHover
                                             : (hitThumb(mouseLogical_) ? t.histScrollThumbHover : t.histScrollThumb);
            fillRoundSolid(g, RectF(thumb.X, thumb.Y, sx(4.5f), thumb.Height), sx(2.25f), thumbColor);
        }
    }

    drawTextCentered(g, L"单击记录复用结果 · 滚轮浏览更多", *fUi11_, t.textFaint,
                     RectF(px, py + sy(histRect_.Height) - sy(27.0f), pr - px, sy(20.0f)));
}

// ---------------------------------------------------------------------------------------
// Shared page button
// ---------------------------------------------------------------------------------------

void App::drawActionButton(Graphics& g, const std::wstring& controlId, const RectF& logicalRect, const std::wstring& label,
                           const Font& font, int style) {
    const Theme& t = theme_;
    const UiControl* ctrl = findControl(controlId);
    const float hov = ctrl ? ctrl->hover : 0.0f;
    const float press = ctrl ? std::clamp(std::max(ctrl->pressed ? 1.0f : 0.0f, ctrl->pulse), 0.0f, 1.0f) : 0.0f;

    Color top, bottom, border, text, shadow;
    float radius = 12.0f;
    float pressY = 2.2f;
    float hoverY = 1.1f;
    if (style == 0) {  // primary
        top = mixC(t.primaryTop, t.primaryHoverTop, hov);
        bottom = mixC(t.primaryBottom, t.primaryHoverBottom, hov);
        border = t.primaryBorder;
        text = t.primaryText;
        shadow = t.primaryShadow;
        radius = 14.0f;
        pressY = 2.8f;
    } else if (style == 1) {  // secondary
        top = mixC(t.secondaryTop, t.secondaryHoverTop, hov);
        bottom = mixC(t.secondaryBottom, t.secondaryHoverBottom, hov);
        border = mixC(t.secondaryBorder, t.secondaryHoverBorder, hov);
        text = t.secondaryText;
        shadow = t.secondaryShadow;
        radius = 12.0f;
        pressY = 2.0f;
    } else {  // small back chip
        top = mixC(t.backChipBg, t.backChipHoverBg, hov);
        bottom = top;
        border = mixC(t.backChipBorder, t.backChipHoverBorder, hov);
        text = t.backChipText;
        shadow = t.secondaryShadow;
        radius = 10.0f;
        pressY = 1.2f;
        hoverY = 0.5f;
    }

    RectF lr = logicalRect;
    lr.Y += -hoverY * hov + pressY * press;
    const RectF r = sr(lr);
    const float rad = sx(radius);

    if (shadow.GetA() > 0) {
        const float shOff = (style == 0 ? 3.8f : 2.6f) - 2.2f * press;
        fillRoundSolid(g, sr(RectF(lr.X, lr.Y + shOff, lr.Width, lr.Height)), rad,
                       withAlpha(shadow, static_cast<int>(shadow.GetA() * (1.0f - 0.55f * press))));
    }

    fillRoundGradient(g, r, rad, top, bottom);
    if (press > 0.0f) {
        fillRoundSolid(g, r, rad, withAlpha(t.pressOverlay, static_cast<int>(t.pressOverlay.GetA() * press)));
    }
    border = mixC(border, t.pressRing, 0.78f * press);
    strokeRound(g, r, rad, border, lineW(1.0f + 0.6f * press));
    if (press > 0.02f) {
        const float grow = sx(1.2f) * press;
        strokeRound(g, RectF(r.X - grow, r.Y - grow, r.Width + grow * 2.0f, r.Height + grow * 2.0f), rad + grow,
                    withAlpha(t.pressRing, static_cast<int>(155.0f * press)), lineW(1.4f));
    }
    if (style == 0) {
        GraphicsPath path;
        buildRoundRect(path, r, rad);
        GraphicsState st = g.Save();
        g.SetClip(&path);
        const RectF glossR(r.X, r.Y, r.Width, r.Height * 0.48f);
        LinearGradientBrush gloss(glossR, Color(static_cast<int>((30.0f + 12.0f * hov) * (1.0f - 0.5f * press)), 255, 255, 255),
                                  Color(0, 255, 255, 255), LinearGradientModeVertical);
        g.FillRectangle(&gloss, glossR);
        g.Restore(st);
    }
    drawTextCentered(g, label, font, text, r, 0.0f, 1.2f * press * scale_);
}

// ---------------------------------------------------------------------------------------
// Welcome ("开始") page
// ---------------------------------------------------------------------------------------

void App::drawWelcome(Graphics& g) {
    const Theme& t = theme_;
    const RectF cardL = welcomeCardRect_;
    if (t.cardShadow.GetA() > 0) {
        fillRoundSolid(g, sr(RectF(cardL.X, cardL.Y + 5.0f, cardL.Width, cardL.Height)), sx(26.0f),
                       withAlpha(t.cardShadow, t.light ? 86 : t.cardShadow.GetA()));
    }
    const RectF card = sr(cardL);
    fillRoundGradient(g, card, sx(26.0f), t.pageCardTop, t.pageCardBottom);
    {
        GraphicsPath clip;
        buildRoundRect(clip, card, sx(26.0f));
        GraphicsState st = g.Save();
        g.SetClip(&clip);
        drawGlowFade(g, card.X + card.Width * 0.86f, card.Y + sy(20.0f), card.Width * 0.34f, sy(250.0f),
                     withAlpha(t.pageGlow, t.light ? 34 : 68));
        drawGlowFade(g, card.X + card.Width * 0.05f, card.Y + card.Height + sy(30.0f), card.Width * 0.30f, sy(180.0f),
                     withAlpha(t.dispGlowWarm, t.light ? 26 : 40));
        g.Restore(st);
    }
    strokeRound(g, card, sx(26.0f), t.pageCardBorder, lineW(1.0f));

    // brand block
    drawAppGlyph(g, sr(RectF(cardL.X + 52.0f, cardL.Y + 38.0f, 58.0f, 58.0f)), sx(16.0f));
    const float brandX = sx(cardL.X + 52.0f + 58.0f + 18.0f);
    drawTextLeft(g, L"Precision Calc", *fRes30_, t.textStrong, brandX, sy(cardL.Y + 58.0f));
    drawTextLeft(g, L"高精度桌面计算器 · 欢迎使用", *fPageSub_, t.textMuted, brandX, sy(cardL.Y + 86.0f));

    // small pill, top-right
    {
        const std::wstring pill = L"开始 · 欢迎引导";
        const float tw = textWidth(g, pill, *fPageKicker_);
        RectF pillR(card.X + card.Width - sx(52.0f) - tw - sx(28.0f), card.Y + sy(48.0f), tw + sx(28.0f), sy(28.0f));
        fillRoundSolid(g, pillR, pillR.Height * 0.5f, t.pillBg);
        strokeRound(g, pillR, pillR.Height * 0.5f, t.pillBorder, lineW(1.0f));
        drawTextCentered(g, pill, *fPageKicker_, t.pillText, pillR);
    }

    // hero copy
    drawTextLeft(g, L"把日常计算与超大数精确计算，放进一个干净的桌面工具。", *fPageLead_, t.textStrong,
                 sx(cardL.X + 52.0f), sy(cardL.Y + 122.0f));
    drawTextLeft(g, L"无需联网 · 单文件运行 · 历史记录只保存在本机", *fPageSub_, t.textMuted, sx(cardL.X + 52.0f),
                 sy(cardL.Y + 154.0f));

    // feature cards
    {
        const float fx = cardL.X + 52.0f;
        const float fy = cardL.Y + 190.0f;
        const float gap = 14.0f;
        const float fw = (768.0f - 2.0f * gap) / 3.0f;
        const float fh = 100.0f;
        static const wchar_t* icons[] = {L"+", L"\u221E", L"\u2261"};
        static const wchar_t* titles[] = {L"日常与科学计算", L"高精度大数", L"历史与双主题"};
        static const wchar_t* descLine1[] = {
            L"四则、括号、三角、方根、幂运算",
            L"阶乘、超大整数、循环小数",
            L"自动保存历史记录",
        };
        static const wchar_t* descLine2[] = {
            L"边输入边实时预览结果",
            L"精确分数，突破普通计算器上限",
            L"暗色 / 亮色主题与三种数字分组",
        };
        for (int i = 0; i < 3; ++i) {
            const RectF rl(fx + static_cast<float>(i) * (fw + gap), fy, fw, fh);
            const RectF r = sr(rl);
            fillRoundGradient(g, r, sx(14.0f), t.featureTop, t.featureBottom);
            strokeRound(g, r, sx(14.0f), t.featureBorder, lineW(1.0f));

            const RectF iconR = sr(RectF(rl.X + 18.0f, rl.Y + 18.0f, 36.0f, 36.0f));
            fillRoundSolid(g, iconR, sx(18.0f), t.featureIconBg);
            drawTextCentered(g, icons[i], *fFeatureIcon_, t.featureIconText, iconR);
            drawTextLeft(g, titles[i], *fFeatureTitle_, t.featureTitle, sx(rl.X + 66.0f), sy(rl.Y + 33.0f));
            drawTextLeft(g, descLine1[i], *fFeatureDesc_, t.featureDesc, sx(rl.X + 66.0f), sy(rl.Y + 54.0f));
            drawTextLeft(g, descLine2[i], *fFeatureDesc_, t.featureDesc, sx(rl.X + 66.0f), sy(rl.Y + 72.0f));
        }
    }

    // notes box
    {
        const RectF nl(cardL.X + 52.0f, cardL.Y + 312.0f, 768.0f, 184.0f);
        const RectF nr = sr(nl);
        fillRoundGradient(g, nr, sx(16.0f), t.noteBg, t.light ? mixC(t.noteBg, t.noteBorder, 0.20f) : mixC(t.noteBg, hexC(0x0C1628), 0.35f));
        strokeRound(g, nr, sx(16.0f), t.noteBorder, lineW(1.0f));

        // header with a small "!" badge
        const float badgeCx = sx(nl.X + 32.0f);
        const float badgeCy = sy(nl.Y + 27.0f);
        SolidBrush badgeBg(withAlpha(t.noteBullet, t.light ? 46 : 52));
        g.FillEllipse(&badgeBg, badgeCx - sx(10.0f), badgeCy - sy(10.0f), sx(20.0f), sy(20.0f));
        drawTextCentered(g, L"!", *fNoteTitle_, t.noteTitle, RectF(badgeCx - sx(10.0f), badgeCy - sy(10.0f), sx(20.0f), sy(20.0f)));
        drawTextLeft(g, L"注意事项", *fNoteTitle_, t.noteTitle, sx(nl.X + 50.0f), sy(nl.Y + 27.0f));

        static const wchar_t* notes[] = {
            L"精确整数与分数使用 C++ Boost 扩展库的 cpp_int 计算，数值越大占用内存越多；实际可精确计算的规模受运行电脑内存与精确位上限限制。",
            L"超出精确上限的结果会自动改用 100 位有效数字的科学计数近似值；极端超出范围时会给出估算提示，而不是简单显示“无穷”。",
            L"之后可在主界面右上角“设置”中切换暗色 / 亮色主题、三位或四位数字分组，也可以重新显示本页面。",
        };
        float noteY = sy(nl.Y + 48.0f);
        for (const wchar_t* note : notes) {
            SolidBrush bdot(t.noteBullet);
            g.FillEllipse(&bdot, sx(nl.X + 30.0f), noteY + sy(9.0f) - sx(2.6f), sx(5.2f), sx(5.2f));
            noteY = drawWrappedText(g, note, *fNoteText_, t.noteText, sx(nl.X + 48.0f), noteY, sx(nl.Width - 48.0f - 24.0f),
                                    sy(18.6f));
            noteY += sy(5.0f);
        }
    }

    // primary call to action
    drawActionButton(g, L"welcome_enter", welcomeEnterRect_, L"进入主界面  \u2192", *fBtnPrimary_, 0);
    drawTextLeft(g, L"按 Enter 也可进入主界面", *fUi11_, t.textFaint, sx(cardL.X + 52.0f),
                 sy(welcomeEnterRect_.Y + welcomeEnterRect_.Height * 0.5f));
}

// ---------------------------------------------------------------------------------------
// Settings page
// ---------------------------------------------------------------------------------------

void App::drawSettings(Graphics& g) {
    const Theme& t = theme_;

    // header
    drawActionButton(g, L"settings_back", setBackRect_, L"\u2190 返回", *fBtnSecondary_, 2);
    drawTextLeft(g, L"设置", *fSettingsTitle_, t.textStrong, sx(144.0f), sy(41.0f));
    drawTextRight(g, L"修改会立即生效并自动保存", *fUi12_, t.textMuted, sx(968.0f), sy(42.0f));

    auto drawCard = [&](const RectF& l) {
        if (t.cardShadow.GetA() > 0) {
            fillRoundSolid(g, sr(RectF(l.X, l.Y + 3.0f, l.Width, l.Height)), sx(18.0f),
                           withAlpha(t.cardShadow, t.light ? 62 : t.cardShadow.GetA()));
        }
        fillRoundGradient(g, sr(l), sx(18.0f), t.pageCardTop, t.pageCardBottom);
        strokeRound(g, sr(l), sx(18.0f), t.pageCardBorder, lineW(1.0f));
    };
    auto drawSectionHeader = [&](const RectF& card, const wchar_t* title, const wchar_t* sub) {
        drawTextLeft(g, title, *fSectionTitle_, t.textStrong, sx(card.X + 26.0f), sy(card.Y + 23.0f));
        drawTextLeft(g, sub, *fSectionSub_, t.textMuted, sx(card.X + 26.0f), sy(card.Y + 45.0f));
    };
    auto drawBadge = [&](float cx, float cy, float rr, bool selected, float hov) {
        if (selected) {
            SolidBrush cb(t.checkBg);
            g.FillEllipse(&cb, cx - rr, cy - rr, rr * 2.0f, rr * 2.0f);
            Pen rp(t.checkRing, lineW(1.2f));
            g.DrawEllipse(&rp, cx - rr, cy - rr, rr * 2.0f, rr * 2.0f);
            Pen mk(t.checkMark, lineW(2.0f));
            mk.SetStartCap(LineCapRound);
            mk.SetEndCap(LineCapRound);
            PointF pts[3] = {{cx - rr * 0.46f, cy + rr * 0.02f},
                             {cx - rr * 0.10f, cy + rr * 0.36f},
                             {cx + rr * 0.48f, cy - rr * 0.34f}};
            g.DrawLines(&mk, pts, 3);
        } else {
            const Color ring = mixC(t.optionBorder, t.optionHoverBorder, hov);
            Pen rp(ring, lineW(1.4f));
            g.DrawEllipse(&rp, cx - rr, cy - rr, rr * 2.0f, rr * 2.0f);
        }
    };

    // ---- card 1: appearance ----
    const RectF card1(70.0f, 86.0f, 860.0f, 166.0f);
    drawCard(card1);
    drawSectionHeader(card1, L"外观", L"选择界面主题，切换后立即生效");
    {
        auto drawThemeOption = [&](const wchar_t* cid, const RectF& rect, bool darkPreview, const wchar_t* title,
                                   const wchar_t* desc, bool selected) {
            const UiControl* ctrl = findControl(cid);
            const float hov = ctrl ? ctrl->hover : 0.0f;
            const float press = ctrl ? std::clamp(std::max(ctrl->pressed ? 1.0f : 0.0f, ctrl->pulse), 0.0f, 1.0f) : 0.0f;
            RectF lr = rect;
            lr.Y += -0.8f * hov + 1.8f * press;
            const RectF r = sr(lr);

            Color top = mixC(selected ? t.optionSelTop : t.optionTop, selected ? t.optionSelHoverTop : t.optionHoverTop, hov);
            Color bottom = mixC(selected ? t.optionSelBottom : t.optionBottom, selected ? t.optionSelHoverBottom : t.optionHoverBottom, hov);
            Color border = selected ? t.optionSelBorder : mixC(t.optionBorder, t.optionHoverBorder, hov);
            border = mixC(border, t.pressRing, 0.65f * press);
            fillRoundGradient(g, r, sx(14.0f), top, bottom);
            if (press > 0.0f) {
                fillRoundSolid(g, r, sx(14.0f), withAlpha(t.pressOverlay, static_cast<int>(t.pressOverlay.GetA() * 0.7f * press)));
            }
            strokeRound(g, r, sx(14.0f), border, lineW(selected ? 1.8f : 1.0f));

            // mini theme preview swatch
            const RectF swL(lr.X + 16.0f, lr.Y + 14.0f, 70.0f, lr.Height - 28.0f);
            const RectF sw = sr(swL);
            const Color swBg = darkPreview ? t.miniDarkBg : t.miniLightBg;
            const Color swPanel = darkPreview ? t.miniDarkPanel : t.miniLightPanel;
            const Color swLine = darkPreview ? t.miniDarkLine : t.miniLightLine;
            fillRoundSolid(g, sw, sx(10.0f), swBg);
            strokeRound(g, sw, sx(10.0f), withAlpha(swLine, darkPreview ? 80 : 120), lineW(1.0f));
            fillRoundSolid(g, sr(RectF(swL.X + 10.0f, swL.Y + 10.0f, swL.Width - 20.0f, swL.Height - 20.0f)), sx(6.0f), swPanel);
            fillRoundSolid(g, sr(RectF(swL.X + 19.0f, swL.Y + 21.0f, swL.Width - 38.0f, 5.0f)), sx(2.5f), swLine);
            fillRoundSolid(g, sr(RectF(swL.X + 19.0f, swL.Y + 31.0f, (swL.Width - 38.0f) * 0.62f, 5.0f)), sx(2.5f),
                           withAlpha(swLine, 170));
            fillRoundSolid(g, sr(RectF(swL.X + 19.0f, swL.Y + 41.0f, 14.0f, 5.0f)), sx(2.5f), hexC(0xFF9A5C));

            const Color titleC = selected ? t.optionSelTitle : t.optionTitle;
            const Color descC = selected ? t.optionSelDesc : t.optionDesc;
            drawTextLeft(g, title, *fOptionTitle_, titleC, sx(lr.X + 104.0f), sy(lr.Y + lr.Height * 0.37f));
            drawTextLeft(g, desc, *fOptionDesc_, descC, sx(lr.X + 104.0f), sy(lr.Y + lr.Height * 0.64f));
            drawBadge(sx(lr.X + lr.Width - 28.0f), sy(lr.Y + lr.Height * 0.5f), sx(10.5f), selected, hov);
        };
        drawThemeOption(L"theme_dark", themeDarkRect_, true, L"暗色", L"深邃护眼，适合夜间使用",
                        themeMode_ == ThemeMode::Dark);
        drawThemeOption(L"theme_light", themeLightRect_, false, L"亮色", L"明亮清晰，适合白天与强光环境",
                        themeMode_ == ThemeMode::Light);
    }

    // ---- card 2: digit grouping ----
    const RectF card2(70.0f, 264.0f, 860.0f, 190.0f);
    drawCard(card2);
    drawSectionHeader(card2, L"数字显示", L"调整结果中数字的分组间隔；不会改变计算结果和复制内容");
    {
        struct GroupDef {
            const wchar_t* id;
            const wchar_t* title;
            const wchar_t* example;
            const wchar_t* desc;
            DigitGrouping mode;
        };
        const GroupDef defs[3] = {
            {L"group_none", L"不分段", L"1234567.89", L"默认 · 紧凑连续", DigitGrouping::None},
            {L"group_three", L"三位一段", L"1 234 567.89", L"千分位 · 国际常用", DigitGrouping::Three},
            {L"group_four", L"四位一段", L"123 4567.89", L"四位分级 · 中文读数", DigitGrouping::Four},
        };
        for (int i = 0; i < 3; ++i) {
            const GroupDef& d = defs[i];
            const bool selected = (groupingMode_ == d.mode);
            const UiControl* ctrl = findControl(d.id);
            const float hov = ctrl ? ctrl->hover : 0.0f;
            const float press = ctrl ? std::clamp(std::max(ctrl->pressed ? 1.0f : 0.0f, ctrl->pulse), 0.0f, 1.0f) : 0.0f;
            RectF lr = groupRects_[i];
            lr.Y += -0.8f * hov + 1.8f * press;
            const RectF r = sr(lr);

            Color top = mixC(selected ? t.optionSelTop : t.optionTop, selected ? t.optionSelHoverTop : t.optionHoverTop, hov);
            Color bottom = mixC(selected ? t.optionSelBottom : t.optionBottom, selected ? t.optionSelHoverBottom : t.optionHoverBottom, hov);
            Color border = selected ? t.optionSelBorder : mixC(t.optionBorder, t.optionHoverBorder, hov);
            border = mixC(border, t.pressRing, 0.65f * press);
            fillRoundGradient(g, r, sx(14.0f), top, bottom);
            if (press > 0.0f) {
                fillRoundSolid(g, r, sx(14.0f), withAlpha(t.pressOverlay, static_cast<int>(t.pressOverlay.GetA() * 0.7f * press)));
            }
            strokeRound(g, r, sx(14.0f), border, lineW(selected ? 1.8f : 1.0f));

            const Color titleC = selected ? t.optionSelTitle : t.optionTitle;
            const Color descC = selected ? t.optionSelDesc : t.optionDesc;
            drawTextLeft(g, d.title, *fOptionTitle_, titleC, sx(lr.X + 18.0f), sy(lr.Y + 23.0f));
            drawTextLeft(g, d.example, *fOptionExample_, selected ? t.optionSelTitle : t.optionTitle, sx(lr.X + 18.0f),
                         sy(lr.Y + 52.0f));
            drawTextLeft(g, d.desc, *fOptionDesc_, descC, sx(lr.X + 18.0f), sy(lr.Y + 80.0f));
            drawBadge(sx(lr.X + lr.Width - 25.0f), sy(lr.Y + 23.0f), sx(10.5f), selected, hov);
        }
    }

    // ---- card 3: onboarding page ----
    const RectF card3(70.0f, 466.0f, 860.0f, 110.0f);
    drawCard(card3);
    drawTextLeft(g, L"开始界面", *fSectionTitle_, t.textStrong, sx(card3.X + 26.0f), sy(card3.Y + 30.0f));
    drawTextLeft(g, L"重新查看首次启动时的介绍与注意事项；不会清除当前设置或历史记录。", *fSectionSub_, t.textMuted,
                 sx(card3.X + 26.0f), sy(card3.Y + 55.0f));
    drawActionButton(g, L"reshow_welcome", reshowRect_, L"重新显示开始界面", *fBtnSecondary_, 1);

    // footer
    drawTextCentered(g, L"设置会自动保存 · 仅存储在本机 · Precision Calc 1.1.0", *fSettingsFoot_, t.textFaint,
                     RectF(sx(70.0f), sy(596.0f), sx(860.0f), sy(20.0f)));
}

}  // namespace ui
