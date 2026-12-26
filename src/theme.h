// Precision Calc - semantic colour themes (dark / light)
// SPDX-License-Identifier: MIT
#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

namespace ui {

struct ButtonTheme {
    Gdiplus::Color top;
    Gdiplus::Color hoverTop;
    Gdiplus::Color bottom;
    Gdiplus::Color hoverBottom;
    Gdiplus::Color border;
    Gdiplus::Color hoverBorder;
    Gdiplus::Color text;
    Gdiplus::Color shadow;
};

// Every colour used by the custom-drawn UI. Keeping them in one semantic table makes the
// dark and light themes complete and easy to audit.
struct Theme {
    bool light = false;

    // window backdrop
    Gdiplus::Color bgTop, bgBottom;
    Gdiplus::Color glow1, glow2, glow3, glow4;

    // general text / surfaces
    Gdiplus::Color textStrong, textBody, textMuted, textFaint;
    Gdiplus::Color accent, accentSoft;
    Gdiplus::Color cardShadow;

    // display card
    Gdiplus::Color dispTop, dispBottom, dispBorder;
    Gdiplus::Color dispGlowBlue, dispGlowWarm;
    Gdiplus::Color chipBg, chipHoverBg, chipBorder, chipHoverBorder, chipText;
    Gdiplus::Color chipDisabledBg, chipDisabledBorder, chipDisabledText;
    Gdiplus::Color modeDegBg, modeDegHoverBg, modeDegBorder, modeDegHoverBorder, modeDegText;
    Gdiplus::Color modeRadBg, modeRadHoverBg, modeRadBorder, modeRadHoverBorder, modeRadText;
    Gdiplus::Color placeholder, exprText;
    Gdiplus::Color statusText, statusErrorText, statusToastText, statusPendingText;
    Gdiplus::Color dotExact, dotApprox, dotPending, dotError, dotToast;
    Gdiplus::Color resultText, errorText, pendingText;
    Gdiplus::Color longScrollTrack, longScrollThumb;

    // history panel
    Gdiplus::Color histTop, histBottom, histBorder, histDivider;
    Gdiplus::Color histCountBg, histCountText, histCountEmptyBg, histCountEmptyText;
    Gdiplus::Color histClearBg, histClearHoverBg, histClearBorder, histClearHoverBorder, histClearText;
    Gdiplus::Color histItemTop, histItemBottom, histItemHoverTop, histItemHoverBottom;
    Gdiplus::Color histItemBorder, histItemHoverBorder;
    Gdiplus::Color histExpr, histExprHover, histTime, histResult, histStatus, histApprox;
    Gdiplus::Color histPressOverlay;
    Gdiplus::Color histEmptyCircle, histEmptyRing, histEmptyHand, histEmptyDot, histEmptyTitle, histEmptyText, histEmptyGlow;
    Gdiplus::Color histScrollTrack, histScrollThumb, histScrollThumbHover;

    // keypad buttons
    ButtonTheme digit, op, sci, equals, action, constant;
    Gdiplus::Color degOnText, degOnBorderTint, degOffText, degOffBorderTint;
    Gdiplus::Color pressOverlay, pressRing;

    // welcome & settings pages
    Gdiplus::Color pageCardTop, pageCardBottom, pageCardBorder, pageCardShadow, pageGlow;
    Gdiplus::Color pillBg, pillBorder, pillText;
    Gdiplus::Color featureTop, featureBottom, featureBorder, featureIconBg, featureIconText, featureTitle, featureDesc;
    Gdiplus::Color noteBg, noteBorder, noteTitle, noteText, noteBullet;
    Gdiplus::Color primaryTop, primaryHoverTop, primaryBottom, primaryHoverBottom, primaryBorder, primaryText, primaryShadow;
    Gdiplus::Color secondaryTop, secondaryHoverTop, secondaryBottom, secondaryHoverBottom;
    Gdiplus::Color secondaryBorder, secondaryHoverBorder, secondaryText, secondaryShadow;
    Gdiplus::Color optionTop, optionHoverTop, optionBottom, optionHoverBottom, optionBorder, optionHoverBorder, optionTitle, optionDesc;
    Gdiplus::Color optionSelTop, optionSelHoverTop, optionSelBottom, optionSelHoverBottom, optionSelBorder, optionSelTitle, optionSelDesc;
    Gdiplus::Color checkBg, checkRing, checkMark;
    Gdiplus::Color miniDarkBg, miniDarkPanel, miniDarkLine;
    Gdiplus::Color miniLightBg, miniLightPanel, miniLightLine;
    Gdiplus::Color backChipBg, backChipHoverBg, backChipBorder, backChipHoverBorder, backChipText;
};

Theme makeTheme(bool light);

}  // namespace ui
