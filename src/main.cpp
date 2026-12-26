// Precision Calc - a polished, high-precision Windows desktop calculator
// SPDX-License-Identifier: MIT

#include "app.h"

#include <objidl.h>
#include <gdiplus.h>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    Gdiplus::GdiplusStartupInput startupInput;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &startupInput, nullptr) != Gdiplus::Ok) {
        MessageBoxW(nullptr, L"无法初始化图形组件（GDI+）。", L"Precision Calc", MB_ICONERROR | MB_OK);
        return 1;
    }

    const int result = ui::run(instance, showCommand);
    Gdiplus::GdiplusShutdown(token);
    return result;
}
