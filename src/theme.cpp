// Precision Calc - semantic colour themes (dark / light)
// SPDX-License-Identifier: MIT

#include "theme.h"

namespace ui {
namespace {

using Gdiplus::Color;

inline Color C(unsigned rgb, int alpha = 255) {
    return Color(static_cast<BYTE>(alpha), static_cast<BYTE>((rgb >> 16) & 0xFF),
                 static_cast<BYTE>((rgb >> 8) & 0xFF), static_cast<BYTE>(rgb & 0xFF));
}

inline ButtonTheme B(unsigned top, unsigned hoverTop, unsigned bottom, unsigned hoverBottom, unsigned border,
                     unsigned hoverBorder, unsigned text, Color shadow) {
    return ButtonTheme{C(top), C(hoverTop), C(bottom), C(hoverBottom), C(border), C(hoverBorder), C(text), shadow};
}

Theme darkTheme() {
    Theme t{};
    t.light = false;

    t.bgTop = C(0x071021);
    t.bgBottom = C(0x0B1528);
    t.glow1 = Color(74, 38, 122, 196);
    t.glow2 = Color(40, 92, 70, 214);
    t.glow3 = Color(52, 196, 104, 56);
    t.glow4 = Color(26, 38, 144, 160);

    t.textStrong = C(0xEDF4FF);
    t.textBody = C(0xC8DAF2);
    t.textMuted = C(0x93A9C8);
    t.textFaint = C(0x6580A3);
    t.accent = C(0x7FB6FF);
    t.accentSoft = Color(34, 70, 128, 230);
    t.cardShadow = Color(32, 0, 3, 10);

    // display
    t.dispTop = C(0x17253E);
    t.dispBottom = C(0x0F182B);
    t.dispBorder = C(0x2C4469);
    t.dispGlowBlue = Color(34, 76, 156, 232);
    t.dispGlowWarm = Color(24, 255, 140, 84);
    t.chipBg = C(0x1D304C);
    t.chipHoverBg = C(0x2A4468);
    t.chipBorder = C(0x314B6D);
    t.chipHoverBorder = C(0x5277A8);
    t.chipText = C(0xC8DAF2);
    t.chipDisabledBg = C(0x18283F);
    t.chipDisabledBorder = C(0x2A3E5A);
    t.chipDisabledText = C(0x6D84A5);
    t.modeDegBg = C(0x2A2B3C);
    t.modeDegHoverBg = C(0x393A4E);
    t.modeDegBorder = C(0x514C63);
    t.modeDegHoverBorder = C(0x7C7190);
    t.modeDegText = C(0xFFD18A);
    t.modeRadBg = C(0x152E3B);
    t.modeRadHoverBg = C(0x1E3F4F);
    t.modeRadBorder = C(0x2A5965);
    t.modeRadHoverBorder = C(0x3E7F8C);
    t.modeRadText = C(0x8DE8DB);
    t.placeholder = Color(190, 0x52, 0x69, 0x8C);
    t.exprText = C(0x91A9CC);
    t.statusText = C(0x9CB2D0);
    t.statusErrorText = C(0xFFADBC);
    t.statusToastText = C(0x8EE9C8);
    t.statusPendingText = C(0x859CBE);
    t.dotExact = C(0x5FE3B0);
    t.dotApprox = C(0xFFC26A);
    t.dotPending = C(0x6B86AE);
    t.dotError = C(0xFF7F95);
    t.dotToast = C(0x68E6B4);
    t.resultText = C(0xF6FAFF);
    t.errorText = C(0xFFA1B3);
    t.pendingText = C(0x8AA4C9);
    t.longScrollTrack = Color(190, 0x29, 0x3F, 0x60);
    t.longScrollThumb = C(0x7FB0EA);

    // history
    t.histTop = C(0x111D31);
    t.histBottom = C(0x0C1628);
    t.histBorder = C(0x223552);
    t.histDivider = C(0x233754);
    t.histCountBg = C(0x1C385D);
    t.histCountText = C(0x92CCFF);
    t.histCountEmptyBg = C(0x1A2B45);
    t.histCountEmptyText = C(0x7287A6);
    t.histClearBg = C(0x201F30);
    t.histClearHoverBg = C(0x3A2B3E);
    t.histClearBorder = C(0x45384C);
    t.histClearHoverBorder = C(0x74566F);
    t.histClearText = C(0xFFA9B7);
    t.histItemTop = C(0x15243D);
    t.histItemBottom = C(0x111C31);
    t.histItemHoverTop = C(0x20365A);
    t.histItemHoverBottom = C(0x192B49);
    t.histItemBorder = C(0x223654);
    t.histItemHoverBorder = C(0x40659A);
    t.histExpr = C(0x869DBE);
    t.histExprHover = C(0x9BB4D8);
    t.histTime = C(0x617C9F);
    t.histResult = C(0xF3F8FF);
    t.histStatus = C(0x6C85A8);
    t.histApprox = C(0xFFC46E);
    t.histPressOverlay = Color(30, 0, 4, 12);
    t.histEmptyCircle = C(0x15263F);
    t.histEmptyRing = C(0x2E4A70);
    t.histEmptyHand = C(0x7FB2F0);
    t.histEmptyDot = C(0xA9D4FF);
    t.histEmptyTitle = C(0xC2D4EC);
    t.histEmptyText = C(0x738BAC);
    t.histEmptyGlow = Color(36, 60, 132, 204);
    t.histScrollTrack = Color(200, 0x1B, 0x2D, 0x48);
    t.histScrollThumb = C(0x5578A8);
    t.histScrollThumbHover = C(0x7CA6DD);

    // buttons
    t.digit = B(0x1C2D4A, 0x29416A, 0x15233A, 0x1E3356, 0x2D4264, 0x4D6FA2, 0xF4F8FF, Color(66, 0, 4, 12));
    t.op = B(0x223C60, 0x315888, 0x182C49, 0x22436D, 0x365980, 0x5D92CF, 0x84DAFF, Color(70, 0, 4, 12));
    t.sci = B(0x15243C, 0x203558, 0x111B2F, 0x192B49, 0x253A59, 0x436497, 0xAACBFF, Color(60, 0, 4, 12));
    t.equals = B(0xFFB566, 0xFFC585, 0xFF7B56, 0xFF9573, 0xFFD29B, 0xFFE0B4, 0x24140A, Color(88, 255, 118, 78));
    t.action = B(0x1E2F4C, 0x2C4369, 0x16243B, 0x203453, 0x304768, 0x5273A3, 0xFFA3B2, Color(64, 0, 4, 12));
    t.constant = B(0x1C2C45, 0x283E61, 0x142037, 0x1C2E4C, 0x2E4463, 0x48699A, 0xFFD08A, Color(64, 0, 4, 12));
    t.degOnText = C(0xFFCB82);
    t.degOnBorderTint = C(0x8A633C);
    t.degOffText = C(0x84E7D9);
    t.degOffBorderTint = C(0x2D817A);
    t.pressOverlay = Color(52, 0, 4, 12);
    t.pressRing = C(0xCFEAFF);

    // welcome / settings
    t.pageCardTop = C(0x172740);
    t.pageCardBottom = C(0x0F1B30);
    t.pageCardBorder = C(0x2E486E);
    t.pageCardShadow = Color(34, 0, 3, 10);
    t.pageGlow = Color(40, 76, 156, 232);
    t.pillBg = C(0x1C385D);
    t.pillBorder = C(0x365A86);
    t.pillText = C(0x9CD0FF);
    t.featureTop = C(0x15253E);
    t.featureBottom = C(0x101B30);
    t.featureBorder = C(0x2A4264);
    t.featureIconBg = C(0x1E3C63);
    t.featureIconText = C(0x8DD4FF);
    t.featureTitle = C(0xEAF3FF);
    t.featureDesc = C(0x8FA8C9);
    t.noteBg = C(0x1B2A40);
    t.noteBorder = C(0x3D5A7D);
    t.noteTitle = C(0xFFD08A);
    t.noteText = C(0xAFC3DD);
    t.noteBullet = C(0xFFC26A);
    t.primaryTop = C(0x4C9BFF);
    t.primaryHoverTop = C(0x66ADFF);
    t.primaryBottom = C(0x2F7AE8);
    t.primaryHoverBottom = C(0x3F8BF5);
    t.primaryBorder = C(0x8FC4FF);
    t.primaryText = C(0xFFFFFF);
    t.primaryShadow = Color(72, 37, 99, 235);
    t.secondaryTop = C(0x1B2D49);
    t.secondaryHoverTop = C(0x27405F);
    t.secondaryBottom = C(0x15243B);
    t.secondaryHoverBottom = C(0x1D3352);
    t.secondaryBorder = C(0x34516F);
    t.secondaryHoverBorder = C(0x5378A8);
    t.secondaryText = C(0xC8DAF2);
    t.secondaryShadow = Color(55, 0, 4, 12);
    t.optionTop = C(0x132139);
    t.optionHoverTop = C(0x1B3050);
    t.optionBottom = C(0x0F1B2F);
    t.optionHoverBottom = C(0x162946);
    t.optionBorder = C(0x2A4163);
    t.optionHoverBorder = C(0x456694);
    t.optionTitle = C(0xDDEAFF);
    t.optionDesc = C(0x839DBE);
    t.optionSelTop = C(0x1B3558);
    t.optionSelHoverTop = C(0x22436C);
    t.optionSelBottom = C(0x142946);
    t.optionSelHoverBottom = C(0x19365B);
    t.optionSelBorder = C(0x6AAEFF);
    t.optionSelTitle = C(0xFFFFFF);
    t.optionSelDesc = C(0x9FC1E8);
    t.checkBg = C(0x3C8CFF);
    t.checkRing = C(0x8FC4FF);
    t.checkMark = C(0xFFFFFF);
    t.miniDarkBg = C(0x0C1628);
    t.miniDarkPanel = C(0x1A2D49);
    t.miniDarkLine = C(0x86B6F0);
    t.miniLightBg = C(0xEEF4FC);
    t.miniLightPanel = C(0xFFFFFF);
    t.miniLightLine = C(0x57789F);
    t.backChipBg = C(0x1A2C46);
    t.backChipHoverBg = C(0x27415F);
    t.backChipBorder = C(0x324F72);
    t.backChipHoverBorder = C(0x5379A8);
    t.backChipText = C(0xC8DAF2);
    return t;
}

Theme lightTheme() {
    Theme t{};
    t.light = true;

    t.bgTop = C(0xEFF4FB);
    t.bgBottom = C(0xDDE8F5);
    t.glow1 = Color(54, 170, 210, 255);
    t.glow2 = Color(38, 255, 196, 150);
    t.glow3 = Color(46, 255, 176, 120);
    t.glow4 = Color(30, 176, 214, 238);

    t.textStrong = C(0x15243C);
    t.textBody = C(0x2C4567);
    t.textMuted = C(0x587192);
    t.textFaint = C(0x8297B3);
    t.accent = C(0x2468C8);
    t.accentSoft = Color(40, 214, 232, 255);
    t.cardShadow = Color(34, 30, 70, 120);

    // display
    t.dispTop = C(0xFFFFFF);
    t.dispBottom = C(0xF1F6FE);
    t.dispBorder = C(0xC9D9ED);
    t.dispGlowBlue = Color(28, 88, 160, 235);
    t.dispGlowWarm = Color(20, 255, 170, 110);
    t.chipBg = C(0xFFFFFF);
    t.chipHoverBg = C(0xEAF2FD);
    t.chipBorder = C(0xCBD9EC);
    t.chipHoverBorder = C(0x6E9CDA);
    t.chipText = C(0x2E4D75);
    t.chipDisabledBg = C(0xF2F6FB);
    t.chipDisabledBorder = C(0xDDE6F1);
    t.chipDisabledText = C(0x9AAEC8);
    t.modeDegBg = C(0xFFF1DD);
    t.modeDegHoverBg = C(0xFFE6C4);
    t.modeDegBorder = C(0xE6C28E);
    t.modeDegHoverBorder = C(0xD9A55C);
    t.modeDegText = C(0xA85C08);
    t.modeRadBg = C(0xE1F6F2);
    t.modeRadHoverBg = C(0xD2F0EA);
    t.modeRadBorder = C(0xA7D9D0);
    t.modeRadHoverBorder = C(0x6FC2B5);
    t.modeRadText = C(0x0C786D);
    t.placeholder = Color(210, 0x82, 0x98, 0xB6);
    t.exprText = C(0x4F6A8F);
    t.statusText = C(0x587294);
    t.statusErrorText = C(0xC42F4C);
    t.statusToastText = C(0x0D8562);
    t.statusPendingText = C(0x7B90AD);
    t.dotExact = C(0x18A36F);
    t.dotApprox = C(0xD98A1F);
    t.dotPending = C(0x8CA1BD);
    t.dotError = C(0xE14C66);
    t.dotToast = C(0x21A97A);
    t.resultText = C(0x10203A);
    t.errorText = C(0xC62F4B);
    t.pendingText = C(0x8CA2BF);
    t.longScrollTrack = Color(220, 0xD3, 0xE0, 0xF0);
    t.longScrollThumb = C(0x6D95C9);

    // history
    t.histTop = C(0xFFFFFF);
    t.histBottom = C(0xF4F8FE);
    t.histBorder = C(0xCFDDED);
    t.histDivider = C(0xE3ECF6);
    t.histCountBg = C(0xE8F2FF);
    t.histCountText = C(0x2468BC);
    t.histCountEmptyBg = C(0xEEF4FB);
    t.histCountEmptyText = C(0x8CA0BB);
    t.histClearBg = C(0xFFF1F3);
    t.histClearHoverBg = C(0xFFE3E8);
    t.histClearBorder = C(0xF1C5CD);
    t.histClearHoverBorder = C(0xE49AA7);
    t.histClearText = C(0xC83C52);
    t.histItemTop = C(0xFAFCFF);
    t.histItemBottom = C(0xF3F8FE);
    t.histItemHoverTop = C(0xEEF6FF);
    t.histItemHoverBottom = C(0xE4F0FF);
    t.histItemBorder = C(0xDEE8F3);
    t.histItemHoverBorder = C(0x9DC1E8);
    t.histExpr = C(0x607B9D);
    t.histExprHover = C(0x3F5F87);
    t.histTime = C(0x8CA2BE);
    t.histResult = C(0x10203A);
    t.histStatus = C(0x768CAA);
    t.histApprox = C(0xC07412);
    t.histPressOverlay = Color(24, 20, 55, 80);
    t.histEmptyCircle = C(0xEAF2FB);
    t.histEmptyRing = C(0xBCD2EA);
    t.histEmptyHand = C(0x5384C2);
    t.histEmptyDot = C(0x2A5FA8);
    t.histEmptyTitle = C(0x2C476B);
    t.histEmptyText = C(0x748DAD);
    t.histEmptyGlow = Color(18, 140, 180, 240);
    t.histScrollTrack = Color(230, 0xD9, 0xE5, 0xF3);
    t.histScrollThumb = C(0xA9C0DD);
    t.histScrollThumbHover = C(0x7DA4D2);

    // buttons
    t.digit = B(0xFFFFFF, 0xFFFFFF, 0xEEF3FB, 0xE3EEFC, 0xCBD9EC, 0x7FA9E2, 0x15243D, Color(28, 32, 64, 110));
    t.op = B(0xE8F2FF, 0xDCEBFF, 0xD4E4FB, 0xC6DCF9, 0xA6C4EE, 0x6FA2E6, 0x0F5FBA, Color(28, 42, 74, 120));
    t.sci = B(0xF9FBFF, 0xFFFFFF, 0xE9F0F9, 0xE0EBF8, 0xD3DFEF, 0x86AEDF, 0x2C63A6, Color(28, 36, 64, 95));
    t.equals = B(0xFFB15F, 0xFFC07B, 0xFF7B54, 0xFF906E, 0xF0A055, 0xFFD9B0, 0x2A160A, Color(88, 255, 122, 78));
    t.action = B(0xFFF4F6, 0xFFE9ED, 0xFFE4E9, 0xFFD6DE, 0xF1C4CC, 0xE598A5, 0xC63A51, Color(30, 36, 58, 95));
    t.constant = B(0xFFF8EC, 0xFFF1DC, 0xFFEED8, 0xFFE4C4, 0xEAD1A8, 0xD8AE70, 0xA9620E, Color(30, 36, 58, 95));
    t.degOnText = C(0xB1680E);
    t.degOnBorderTint = C(0xD8A45C);
    t.degOffText = C(0x0D7C71);
    t.degOffBorderTint = C(0x62B9AD);
    t.pressOverlay = Color(40, 26, 60, 92);
    t.pressRing = C(0x2E6FD0);

    // welcome / settings
    t.pageCardTop = C(0xFFFFFF);
    t.pageCardBottom = C(0xF6FAFF);
    t.pageCardBorder = C(0xCFDFF0);
    t.pageCardShadow = Color(38, 34, 80, 110);
    t.pageGlow = Color(20, 110, 180, 240);
    t.pillBg = C(0xE8F2FF);
    t.pillBorder = C(0xBED6F0);
    t.pillText = C(0x2264B8);
    t.featureTop = C(0xF9FBFF);
    t.featureBottom = C(0xEEF5FE);
    t.featureBorder = C(0xD5E2F2);
    t.featureIconBg = C(0xE3F0FF);
    t.featureIconText = C(0x1E6CC4);
    t.featureTitle = C(0x16263F);
    t.featureDesc = C(0x637C9D);
    t.noteBg = C(0xFFF9EF);
    t.noteBorder = C(0xECD8B6);
    t.noteTitle = C(0xA05C0C);
    t.noteText = C(0x4D5F7B);
    t.noteBullet = C(0xD68A1A);
    t.primaryTop = C(0x3E92FF);
    t.primaryHoverTop = C(0x57A2FF);
    t.primaryBottom = C(0x236BD8);
    t.primaryHoverBottom = C(0x3381EC);
    t.primaryBorder = C(0x6CA8F2);
    t.primaryText = C(0xFFFFFF);
    t.primaryShadow = Color(70, 37, 99, 225);
    t.secondaryTop = C(0xFFFFFF);
    t.secondaryHoverTop = C(0xF2F8FF);
    t.secondaryBottom = C(0xECF3FC);
    t.secondaryHoverBottom = C(0xE2EEFC);
    t.secondaryBorder = C(0xC5D6EB);
    t.secondaryHoverBorder = C(0x7DA5DA);
    t.secondaryText = C(0x27486F);
    t.secondaryShadow = Color(28, 36, 64, 85);
    t.optionTop = C(0xFBFDFF);
    t.optionHoverTop = C(0xFFFFFF);
    t.optionBottom = C(0xF2F7FD);
    t.optionHoverBottom = C(0xE9F3FF);
    t.optionBorder = C(0xD5E1F0);
    t.optionHoverBorder = C(0x8DB2E3);
    t.optionTitle = C(0x1A2C47);
    t.optionDesc = C(0x6B83A3);
    t.optionSelTop = C(0xECF5FF);
    t.optionSelHoverTop = C(0xE3F0FF);
    t.optionSelBottom = C(0xDCEBFF);
    t.optionSelHoverBottom = C(0xD2E4FF);
    t.optionSelBorder = C(0x3B84E4);
    t.optionSelTitle = C(0x123F7E);
    t.optionSelDesc = C(0x2F5E9B);
    t.checkBg = C(0x2C7BE5);
    t.checkRing = C(0x1E5FBF);
    t.checkMark = C(0xFFFFFF);
    t.miniDarkBg = C(0x0C1628);
    t.miniDarkPanel = C(0x1A2D49);
    t.miniDarkLine = C(0x86B6F0);
    t.miniLightBg = C(0xEEF4FC);
    t.miniLightPanel = C(0xFFFFFF);
    t.miniLightLine = C(0x57789F);
    t.backChipBg = C(0xFFFFFF);
    t.backChipHoverBg = C(0xF0F6FE);
    t.backChipBorder = C(0xCBD9EC);
    t.backChipHoverBorder = C(0x7FA5D8);
    t.backChipText = C(0x35557E);
    return t;
}

}  // namespace

Theme makeTheme(bool light) { return light ? lightTheme() : darkTheme(); }

}  // namespace ui
