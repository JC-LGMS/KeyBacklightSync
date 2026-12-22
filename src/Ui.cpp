// SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "KeyBacklightSync.h"

namespace kbs {
// ---------------------------------------------------------------------------
// Icône de zone de notification et menu
// ---------------------------------------------------------------------------
void BuildTrayTip(std::wstring& tip) {
    tip.clear();
    tip.reserve(128);
    tip = L"KeyBacklight Sync — ";
    if (!g.engine.kbdAvailable) {
        tip += T(L"clavier indisponible", L"keyboard unavailable");
        return;
    }
    if (g.engine.lidKnown && !g.engine.lidOpen) {
        tip += T(L"gestion suspendue (écran interne fermé)",
                 L"management suspended (internal screen closed)");
        return;
    }
    tip += T(L"écran ", L"screen ");
    if (g.engine.screenValid) {
        wchar_t value[16];
        _snwprintf_s(value, _TRUNCATE, L"%d %%",
                     g.engine.screenBrightness);
        tip += value;
    } else {
        tip += L"?";
    }
    tip += T(L", clavier ", L", keyboard ");
    if (g.engine.appliedLevel < 0) {
        tip += L"?";
    } else {
        tip += kLevelInlineNames[g.engine.appliedLevel];
    }
    if (g.engine.idleOff) {
        tip += T(L" (minuteur)", L" (timer)");
    }
}

void EnsureTrayIcon() {
    if (g.trayAdded || !g.window) {
        return;
    }
    if (!g.trayIcon) {
        HINSTANCE inst = reinterpret_cast<HINSTANCE>(
            GetWindowLongPtrW(g.window, GWLP_HINSTANCE));
        g.trayIcon = reinterpret_cast<HICON>(LoadImageW(
            inst, MAKEINTRESOURCEW(1), IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
            LR_DEFAULTCOLOR));
    }
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g.window;
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = kTrayCallback;
    nid.hIcon = g.trayIcon;
    BuildTrayTip(g.trayTip);
    wcsncpy_s(nid.szTip, g.trayTip.c_str(), _TRUNCATE);
    g.trayAdded = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
    if (g.trayAdded) {
        g.lastTrayTip = g.trayTip;
        g.trayTipSent = true;
    }
}

void UpdateTrayTip() {
    if (!g.trayAdded || !g.window) {
        return;
    }
    BuildTrayTip(g.trayTip);
    if (g.trayTipSent && g.lastTrayTip == g.trayTip) {
        return;
    }
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g.window;
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_TIP;
    wcsncpy_s(nid.szTip, g.trayTip.c_str(), _TRUNCATE);
    if (Shell_NotifyIconW(NIM_MODIFY, &nid)) {
        g.lastTrayTip = g.trayTip;
        g.trayTipSent = true;
    }
}

void ShowMainWindow() {
    if (!g.window) {
        return;
    }
    EnsureGuiCreated();
    if (IsIconic(g.window)) {
        ShowWindow(g.window, SW_RESTORE);
    }
    ShowWindow(g.window, SW_SHOWNORMAL);
    SetForegroundWindow(g.window);
}

// L'écriture WMI est différée par message posté : un appel COM sortant est
// interdit pendant un appel Windows d'entrée/synchronisation (clic, menu).
void SetScreenBrightness(int target) {
    if (target < 0 || target > 100 || !g.engine.screenValid) {
        if (!g.engine.screenValid) {
            SetDiagError(DiagError::ScreenUnavailable);
            ShowError(T(L"Luminosité de l'écran indisponible (WMI).",
                        L"Screen brightness unavailable (WMI)."));
            Refresh();
        }
        return;
    }
    const int current = g.pendingBrightness >= 0 ? g.pendingBrightness
                                                 : g.engine.screenBrightness;
    if (target == current) {
        return;
    }
    g.pendingBrightness = target;
    PostMessageW(g.window, kMsgApplyBrightness, 0, 0);
}

void ApplyPendingBrightness() {
    const int target = g.pendingBrightness;
    g.pendingBrightness = -1;
    if (target < 0 || target > 100) {
        return;
    }
    if (!g_wmi.Write(target)) {
        SetDiagError(DiagError::ScreenWrite);
        ShowError(T(L"Impossible de régler la luminosité de l'écran.",
                    L"Cannot set screen brightness."));
        Refresh();
        return;
    }
    if (g_lastError == DiagError::ScreenWrite ||
        g_lastError == DiagError::ScreenUnavailable) {
        SetDiagError(DiagError::None);
    }
    g.engine.screenBrightness = target;
    int readBack = -1;
    if (g_wmi.Read(readBack)) {
        g.engine.screenValid = true;
        g.engine.screenBrightness = readBack;
    }
    ApplyUserChange();
    Refresh();
}

void OnMenuCommand(UINT cmd) {
    if (cmd == 0) {
        return;
    }
    if (cmd == kMenuOpen) {
        ShowMainWindow();
        return;
    }
    if (cmd == kMenuSync) {
        g.cfg.syncEnabled = !g.cfg.syncEnabled;
        if (PersistField(L"SyncEnabled", g.cfg.syncEnabled ? 1 : 0)) {
            ApplyUserChange();
        }
        Refresh();
        return;
    }
    if (cmd == kMenuTimer) {
        g.cfg.timerEnabled = !g.cfg.timerEnabled;
        if (PersistField(L"TimerEnabled", g.cfg.timerEnabled ? 1 : 0)) {
            g.engine.idleOff = false;
            UpdateHooks();
            ApplyUserChange();
        } else {
            UpdateHooks();
        }
        Refresh();
        return;
    }
    if (cmd >= kMenuBrightBase && cmd < kMenuBrightBase + kBrightPresetCount) {
        SetScreenBrightness(kBrightPresets[cmd - kMenuBrightBase]);
        Refresh();
        return;
    }
    if (cmd >= kMenuKbdBase && cmd < kMenuKbdBase + 3) {
        g.cfg.manualLevel = static_cast<int>(cmd - kMenuKbdBase);
        g.cfg.syncEnabled = false;  // choix manuel : quitte le suivi écran
        const bool ok = PersistFields(
            {{L"ManualLevel", static_cast<DWORD>(g.cfg.manualLevel)},
             {L"SyncEnabled", 0}});
        if (ok) {
            ApplyUserChange();
        }
        Refresh();
        return;
    }
    if (cmd == kMenuAbout) {
        ShowThemedMessage(g.window, BuildAboutText(), false,
                          T(L"À propos de KeyBacklight Sync",
                            L"About KeyBacklight Sync"),
                          true, true);
        return;
    }
    if (cmd == kMenuExit) {
        g.quitting = true;
        PostMessageW(g.window, WM_CLOSE, 0, 0);
        return;
    }
}

void ShowTrayMenu() {
    if (!g.window) {
        return;
    }
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        return;
    }
    AppendMenuW(menu, MF_STRING, kMenuOpen,
                T(L"Ouvrir KeyBacklight Sync", L"Open KeyBacklight Sync"));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu,
                MF_STRING | (g.cfg.syncEnabled ? MF_CHECKED : MF_UNCHECKED),
                kMenuSync, T(L"Suivi écran → clavier",
                             L"Screen → keyboard sync"));
    AppendMenuW(menu,
                MF_STRING | (g.cfg.timerEnabled ? MF_CHECKED : MF_UNCHECKED),
                kMenuTimer, T(L"Minuteur d'extinction", L"Back-off timer"));

    HMENU brightMenu = CreatePopupMenu();
    for (int i = 0; i < kBrightPresetCount; ++i) {
        wchar_t label[16];
        _snwprintf_s(label, _TRUNCATE, L"%d %%", kBrightPresets[i]);
        const bool checked = g.engine.screenValid &&
                             g.engine.screenBrightness == kBrightPresets[i];
        AppendMenuW(brightMenu,
                    MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED),
                    kMenuBrightBase + i, label);
    }
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(brightMenu),
                T(L"Luminosité de l'écran", L"Screen brightness"));

    HMENU kbdMenu = CreatePopupMenu();
    for (int level = 0; level < 3; ++level) {
        const bool checked =
            g.engine.kbdAvailable && g.engine.appliedLevel == level;
        AppendMenuW(kbdMenu,
                    MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED),
                    kMenuKbdBase + level, kLevelNames[level]);
    }
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(kbdMenu),
                T(L"Rétroéclairage du clavier", L"Keyboard backlight"));

    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kMenuAbout,
                T(L"À propos de KeyBacklight Sync…",
                  L"About KeyBacklight Sync…"));
    AppendMenuW(menu, MF_STRING, kMenuExit, T(L"Quitter", L"Quit"));

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(g.window);
    const UINT cmd = TrackPopupMenu(
        menu, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0,
        g.window, nullptr);
    PostMessageW(g.window, WM_NULL, 0, 0);
    DestroyMenu(menu);
    OnMenuCommand(cmd);
    ScheduleNextTimer();
}

// ---------------------------------------------------------------------------
// Dessin (GDI+ pour les formes, GDI pour le texte)
// ---------------------------------------------------------------------------
void AddRoundRect(GraphicsPath& path, REAL x, REAL y, REAL w, REAL h,
                  REAL radius) {
    if (radius * 2 > w) {
        radius = w / 2;
    }
    if (radius * 2 > h) {
        radius = h / 2;
    }
    REAL d = radius * 2;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
}

void DrawCard(Graphics& graphics, const RECT& rect) {
    const REAL radius = static_cast<REAL>(Px(10));
    const REAL x = static_cast<REAL>(rect.left);
    const REAL y = static_cast<REAL>(rect.top);
    const REAL w = static_cast<REAL>(rect.right - rect.left - 1);
    const REAL h = static_cast<REAL>(rect.bottom - rect.top - 1);
    GraphicsPath path;
    AddRoundRect(path, x + 0.5f, y + 0.5f, w, h, radius);
    SolidBrush fill(GdiColor(g.theme.card));
    graphics.FillPath(&fill, &path);
    Pen border(GdiColor(g.theme.border), 1.0f);
    graphics.DrawPath(&border, &path);
}

void DrawSwitch(HDC dc, const RECT& rc, bool on, bool focus) {
    Graphics graphics(dc);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);

    SolidBrush card(GdiColor(g.theme.card));
    graphics.FillRectangle(&card, static_cast<INT>(rc.left),
                           static_cast<INT>(rc.top),
                           static_cast<INT>(rc.right - rc.left),
                           static_cast<INT>(rc.bottom - rc.top));

    const int width = rc.right - rc.left;
    const int height = rc.bottom - rc.top;
    const int trackW = Px(40);
    const int trackH = Px(22);
    const int tx = rc.left + (width - trackW) / 2;
    const int ty = rc.top + (height - trackH) / 2;

    GraphicsPath track;
    AddRoundRect(track, static_cast<REAL>(tx), static_cast<REAL>(ty),
                 static_cast<REAL>(trackW), static_cast<REAL>(trackH),
                 trackH / 2.0f);

    SolidBrush fill(GdiColor(on ? g.theme.accent : g.theme.switchOff));
    graphics.FillPath(&fill, &track);
    if (!on) {
        Pen pen(GdiColor(g.theme.switchOffBorder), 1.5f);
        graphics.DrawPath(&pen, &track);
    }

    const int knobD = trackH - Px(6);
    const REAL kx = on ? static_cast<REAL>(tx + trackW - knobD - Px(3))
                       : static_cast<REAL>(tx + Px(3));
    const REAL ky = static_cast<REAL>(ty + (trackH - knobD) / 2);
    SolidBrush knob(on ? Color(255, 255, 255, 255) : GdiColor(g.theme.switchKnob));
    graphics.FillEllipse(&knob, kx, ky, static_cast<REAL>(knobD),
                         static_cast<REAL>(knobD));

    if (focus) {
        RECT focusRect = rc;
        InflateRect(&focusRect, -Px(2), -Px(2));
        GraphicsPath ring;
        AddRoundRect(ring, static_cast<REAL>(focusRect.left),
                     static_cast<REAL>(focusRect.top),
                     static_cast<REAL>(focusRect.right - focusRect.left - 1),
                     static_cast<REAL>(focusRect.bottom - focusRect.top - 1),
                     static_cast<REAL>(Px(6)));
        Pen pen(GdiColor(g.theme.accent), 1.5f);
        graphics.DrawPath(&pen, &ring);
    }
}

void DrawSegment(HDC dc, const RECT& rc, const wchar_t* text, bool selected,
                 bool focus, HFONT font) {
    Graphics graphics(dc);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
    SolidBrush card(GdiColor(g.theme.card));
    graphics.FillRectangle(&card, static_cast<INT>(rc.left),
                           static_cast<INT>(rc.top),
                           static_cast<INT>(rc.right - rc.left),
                           static_cast<INT>(rc.bottom - rc.top));
    if (rc.right <= rc.left || rc.bottom <= rc.top) {
        return;
    }
    GraphicsPath path;
    AddRoundRect(path, static_cast<REAL>(rc.left) + 0.5f,
                 static_cast<REAL>(rc.top) + 0.5f,
                 static_cast<REAL>(rc.right - rc.left - 1),
                 static_cast<REAL>(rc.bottom - rc.top - 1),
                 static_cast<REAL>(Px(6)));
    if (selected) {
        SolidBrush fill(GdiColor(g.theme.accent));
        graphics.FillPath(&fill, &path);
    } else {
        SolidBrush fill(GdiColor(g.theme.card));
        graphics.FillPath(&fill, &path);
        Pen border(GdiColor(g.theme.border), 1.0f);
        graphics.DrawPath(&border, &path);
    }
    if (focus) {
        Pen ring(GdiColor(selected ? g.theme.onAccent : g.theme.accent), 1.5f);
        graphics.DrawPath(&ring, &path);
    }
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, selected ? g.theme.onAccent : g.theme.text);
    RECT tr = rc;
    DrawTextW(dc, text, -1, &tr,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
}

void DrawStepButton(HDC dc, const RECT& rc, const wchar_t* glyph, bool focus) {
    Graphics graphics(dc);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
    SolidBrush card(GdiColor(g.theme.card));
    graphics.FillRectangle(&card, static_cast<INT>(rc.left),
                           static_cast<INT>(rc.top),
                           static_cast<INT>(rc.right - rc.left),
                           static_cast<INT>(rc.bottom - rc.top));
    if (rc.right <= rc.left || rc.bottom <= rc.top) {
        return;
    }
    GraphicsPath path;
    AddRoundRect(path, static_cast<REAL>(rc.left) + 0.5f,
                 static_cast<REAL>(rc.top) + 0.5f,
                 static_cast<REAL>(rc.right - rc.left - 1),
                 static_cast<REAL>(rc.bottom - rc.top - 1),
                 static_cast<REAL>(Px(5)));
    SolidBrush fill(GdiColor(g.theme.bg));
    graphics.FillPath(&fill, &path);
    Pen border(GdiColor(focus ? g.theme.accent : g.theme.border),
               focus ? 1.5f : 1.0f);
    graphics.DrawPath(&border, &path);
    HGDIOBJ old = SelectObject(dc, g.fontValue);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, g.theme.text);
    RECT tr = rc;
    DrawTextW(dc, glyph, -1, &tr,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
}

void DrawLabel(HDC dc, const std::wstring& text, const RECT& rect, HFONT font,
               COLORREF color, UINT flags) {
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT r = rect;
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &r,
              flags | DT_SINGLELINE | DT_NOPREFIX | DT_VCENTER);
    SelectObject(dc, old);
}

// ---------------------------------------------------------------------------
// Disposition
// ---------------------------------------------------------------------------

void PlaceStepper(RECT& dec, RECT& inc, int rowTop, int rightEdge) {
    const int stepW = Px(26);
    const int stepH = Px(24);
    const int valueW = Px(48);
    const int cy = rowTop + (Px(30) - stepH) / 2;
    inc = {rightEdge - stepW, cy, rightEdge, cy + stepH};
    dec = {rightEdge - stepW - Px(4) - valueW - Px(4) - stepW, cy,
           rightEdge - stepW - Px(4) - valueW - Px(4), cy + stepH};
}

LayoutRects ComputeLayout(int width, int height) {
    (void)height;
    LayoutRects l;
    const int margin = Px(10);
    const int gap = Px(5);
    const int cardW = width - 2 * margin;
    const int pageGap = Px(4);
    const int pageBtnH = Px(32);
    const int pageBtnW = (width - 2 * margin - pageGap) / 2;
    l.control[kIdPageMain] = {margin, margin, margin + pageBtnW,
                              margin + pageBtnH};
    l.control[kIdPageAdvanced] = {margin + pageBtnW + pageGap, margin,
                                  margin + 2 * pageBtnW + pageGap,
                                  margin + pageBtnH};
    const int pageTop = margin + pageBtnH + Px(8);
    int y = pageTop - g.scrollY;
    auto placeCard = [&](RECT& r, int h) {
        r = {margin, y, margin + cardW, y + h};
        y = r.bottom + gap;
    };
    const int switchW = Px(48);
    const int switchH = Px(32);
    auto placeSwitch = [&](const RECT& card, int id) {
        l.control[id] = {card.right - Px(10) - switchW, card.top + Px(20),
                         card.right - Px(10), card.top + Px(20) + switchH};
    };

    if (g.currentPage == 0) {
        placeCard(l.cardSync, Px(220));
        placeCard(l.cardTimer, Px(150));
        placeCard(l.cardManual, Px(72));
        placeCard(l.cardAutostart, Px(72));
        placeCard(l.cardState, Px(100));

        // Carte « Suivi écran → clavier ».
        const int syncInnerL = l.cardSync.left + Px(10);
        const int syncInnerR = l.cardSync.right - Px(10);
        placeSwitch(l.cardSync, kIdSync);
        PlaceStepper(l.control[kIdBrightDec], l.control[kIdBrightInc],
                     l.cardSync.top + Px(74), syncInnerR);
        const int segW = Px(54);
        const int segH = Px(24);
        const int segGap = Px(3);
        const int segTotal = 3 * segW + 2 * segGap;
        const int mapSegLeft = syncInnerR - segTotal;
        const int mapRowsTop = l.cardSync.top + Px(112);
        const int mapRowH = Px(32);
        for (int row = 0; row < 3; ++row) {
            const int rowTop = mapRowsTop + row * mapRowH;
            const int segY = rowTop + (mapRowH - segH) / 2;
            for (int level = 0; level < 3; ++level) {
                const int x = mapSegLeft + level * (segW + segGap);
                l.control[kIdMapBase + row * 3 + level] = {
                    x, segY, x + segW, segY + segH};
            }
        }
        const int threshX = syncInnerL + Px(60);
        const int threshBtnW = Px(24);
        const int threshValW = Px(44);
        auto placeThreshStepper = [&](int row, int idDec, int idInc) {
            const int rowTop = mapRowsTop + row * mapRowH;
            const int cy = rowTop + (mapRowH - Px(24)) / 2;
            const int decX = threshX;
            const int incX = decX + threshBtnW + Px(4) + threshValW + Px(4);
            l.control[idDec] = {decX, cy, decX + threshBtnW, cy + Px(24)};
            l.control[idInc] = {incX, cy, incX + threshBtnW, cy + Px(24)};
        };
        placeThreshStepper(0, kIdT1Dec, kIdT1Inc);
        placeThreshStepper(1, kIdT2Dec, kIdT2Inc);

        // Carte « Minuteur d'extinction ».
        placeSwitch(l.cardTimer, kIdTimer);
        PlaceStepper(l.control[kIdDelayDec], l.control[kIdDelayInc],
                     l.cardTimer.top + Px(74), l.cardTimer.right - Px(10));
        l.control[kIdMouseActivity] = {
            l.cardTimer.right - Px(10) - switchW, l.cardTimer.top + Px(108),
            l.cardTimer.right - Px(10), l.cardTimer.top + Px(108) + switchH};

        // Carte « Clavier (mode manuel) ».
        const int mSegW = Px(54);
        const int mSegH = Px(28);
        const int mGap = Px(3);
        const int mTotal = 3 * mSegW + 2 * mGap;
        const int mLeft = l.cardManual.right - Px(10) - mTotal;
        const int mY = l.cardManual.top + (Px(72) - mSegH) / 2;
        for (int level = 0; level < 3; ++level) {
            const int x = mLeft + level * (mSegW + mGap);
            l.control[kIdManualBase + level] = {x, mY, x + mSegW, mY + mSegH};
        }

        // Carte « Démarrer avec Windows ».
        placeSwitch(l.cardAutostart, kIdAutostart);
        return l;
    }

    placeCard(l.cardTheme, Px(62));
    placeCard(l.cardLang, Px(62));
    placeCard(l.cardParams, Px(72));
    placeCard(l.cardDiag, Px(62));
    placeCard(l.cardReset, Px(62));
    placeCard(l.cardAbout, Px(72));

    // Carte « Thème » et carte « Langue ».
    const int tSegW = Px(56);
    const int tSegH = Px(28);
    const int tGap = Px(4);
    const int tTotal = 3 * tSegW + 2 * tGap;
    const int tLeft = l.cardTheme.right - Px(10) - tTotal;
    const int tY = l.cardTheme.top + (Px(62) - tSegH) / 2;
    const int themeIds[3] = {kIdThemeAuto, kIdThemeLight, kIdThemeDark};
    for (int i = 0; i < 3; ++i) {
        const int x = tLeft + i * (tSegW + tGap);
        l.control[themeIds[i]] = {x, tY, x + tSegW, tY + tSegH};
    }
    const int lLeft = l.cardLang.right - Px(10) - tTotal;
    const int lY = l.cardLang.top + (Px(62) - tSegH) / 2;
    const int langIds[3] = {kIdLangAuto, kIdLangFr, kIdLangEn};
    for (int i = 0; i < 3; ++i) {
        const int x = lLeft + i * (tSegW + tGap);
        l.control[langIds[i]] = {x, lY, x + tSegW, lY + tSegH};
    }

    // Carte « Paramètres » (export / import).
    const int pBtnW = Px(86);
    const int pBtnH = Px(28);
    const int pGap = Px(4);
    const int pTotal = 2 * pBtnW + pGap;
    const int pLeft = l.cardParams.right - Px(10) - pTotal;
    const int pY = l.cardParams.top + (Px(72) - pBtnH) / 2;
    l.control[kIdExport] = {pLeft, pY, pLeft + pBtnW, pY + pBtnH};
    l.control[kIdImport] = {pLeft + pBtnW + pGap, pY,
                            pLeft + pBtnW + pGap + pBtnW, pY + pBtnH};

    // Carte « Réinitialiser ».
    const int rBtnW = Px(130);
    const int rBtnH = Px(28);
    const int rLeft = l.cardReset.right - Px(10) - rBtnW;
    const int rY = l.cardReset.top + (Px(62) - rBtnH) / 2;
    l.control[kIdReset] = {rLeft, rY, rLeft + rBtnW, rY + rBtnH};

    // Carte « À propos ».
    const int aBtnW = Px(100);
    const int aBtnH = Px(28);
    const int aLeft = l.cardAbout.right - Px(10) - aBtnW;
    const int aY = l.cardAbout.top + (Px(72) - aBtnH) / 2;
    l.control[kIdAbout] = {aLeft, aY, aLeft + aBtnW, aY + aBtnH};
    return l;
}

// ---------------------------------------------------------------------------
// Peinture
// ---------------------------------------------------------------------------
void PaintWindow(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT client;
    GetClientRect(hwnd, &client);
    const int width = client.right;
    const int height = client.bottom;
    if (width <= 0 || height <= 0) {
        EndPaint(hwnd, &ps);
        return;
    }

    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, width, height);
    HGDIOBJ oldBitmap = SelectObject(mem, bitmap);

    const LayoutRects L = ComputeLayout(width, height);

    {
        Graphics graphics(mem);
        graphics.SetSmoothingMode(SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
        SolidBrush background(GdiColor(g.theme.bg));
        graphics.FillRectangle(&background, 0, 0, width, height);
        if (g.currentPage == 0) {
            DrawCard(graphics, L.cardSync);
            DrawCard(graphics, L.cardTimer);
            DrawCard(graphics, L.cardManual);
            DrawCard(graphics, L.cardAutostart);
            DrawCard(graphics, L.cardState);
        } else {
            DrawCard(graphics, L.cardTheme);
            DrawCard(graphics, L.cardLang);
            DrawCard(graphics, L.cardParams);
            DrawCard(graphics, L.cardDiag);
            DrawCard(graphics, L.cardReset);
            DrawCard(graphics, L.cardAbout);
        }
    }

    const UINT leftEllipsis =
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS;
    const UINT centered =
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;
    RECT r{};

    if (g.currentPage == 0) {
    // ---- Carte Suivi écran → clavier ----
    const int syncL = L.cardSync.left + Px(10);
    const int syncTitleRight = L.control[kIdSync].left - Px(8);
    r = {syncL, L.cardSync.top + Px(10), syncTitleRight,
         L.cardSync.top + Px(34)};
    DrawLabel(mem, T(L"Suivi écran → clavier", L"Screen → keyboard sync"), r,
              g.fontCardTitle, g.theme.text, leftEllipsis);

    wchar_t subtitle[192];
    if (!g.engine.kbdAvailable) {
        wcscpy_s(subtitle, T(L"Pilote clavier EnergyDrv indisponible.",
                             L"EnergyDrv keyboard driver unavailable."));
    } else if (g.engine.lidKnown && !g.engine.lidOpen) {
        wcscpy_s(subtitle,
                 T(L"Écran interne fermé : gestion du clavier suspendue.",
                   L"Internal screen closed: keyboard management suspended."));
    } else if (!g.cfg.syncEnabled) {
        wcscpy_s(subtitle,
                 T(L"Désactivé : le clavier reste au niveau manuel.",
                   L"Disabled: keyboard stays at manual level."));
    } else if (!g.engine.screenValid) {
        wcscpy_s(subtitle,
                 T(L"Luminosité de l'écran indisponible (WMI).",
                   L"Screen brightness unavailable (WMI)."));
    } else {
        _snwprintf_s(subtitle, _TRUNCATE,
                     T(L"Écran %d %% → clavier %s.",
                       L"Screen %d %% → keyboard %s."),
                     g.engine.screenBrightness,
                     kLevelInlineNames[MapLevel(g.cfg, g.engine.screenBrightness)]);
    }
    r = {syncL, L.cardSync.top + Px(34), syncTitleRight,
         L.cardSync.top + Px(56)};
    DrawLabel(mem, subtitle, r, g.fontSmall, g.theme.muted, leftEllipsis);

    // Ligne luminosité de l'écran.
    {
        const int rowTop = L.cardSync.top + Px(74);
        const RECT& dec = L.control[kIdBrightDec];
        const RECT& inc = L.control[kIdBrightInc];
        r = {syncL, rowTop, dec.left - Px(8), rowTop + Px(30)};
        DrawLabel(mem, T(L"Luminosité de l'écran", L"Screen brightness"), r,
                  g.fontLabel, g.theme.muted, leftEllipsis);
        wchar_t value[16] = L"—";
        if (g.engine.screenValid) {
            _snwprintf_s(value, _TRUNCATE, L"%d %%", g.engine.screenBrightness);
        }
        RECT vr = {dec.right + Px(4), rowTop, inc.left - Px(4),
                   rowTop + Px(30)};
        DrawLabel(mem, value, vr, g.fontValue, g.theme.text, centered);
    }

    // Lignes de correspondance (3 plages).
    const int mapRowsTop = L.cardSync.top + Px(112);
    const int mapRowH = Px(32);
    for (int row = 0; row < 3; ++row) {
        const int rowTop = mapRowsTop + row * mapRowH;
        const int segLeft = L.control[kIdMapBase + row * 3].left;
        r = {syncL, rowTop, segLeft - Px(24), rowTop + Px(30)};
        DrawLabel(mem, row < 2 ? T(L"Écran ≤", L"Screen ≤")
                               : T(L"Écran >", L"Screen >"),
                  r, g.fontLabel, g.theme.muted, leftEllipsis);
        wchar_t value[16];
        RECT vr{};
        if (row == 0) {
            _snwprintf_s(value, _TRUNCATE, L"%d %%", g.cfg.threshLow);
            const RECT& dec = L.control[kIdT1Dec];
            const RECT& inc = L.control[kIdT1Inc];
            vr = {dec.right + Px(4), rowTop, inc.left - Px(4), rowTop + Px(30)};
        } else if (row == 1) {
            _snwprintf_s(value, _TRUNCATE, L"%d %%", g.cfg.threshHigh);
            const RECT& dec = L.control[kIdT2Dec];
            const RECT& inc = L.control[kIdT2Inc];
            vr = {dec.right + Px(4), rowTop, inc.left - Px(4), rowTop + Px(30)};
        } else {
            _snwprintf_s(value, _TRUNCATE, L"%d %%", g.cfg.threshHigh);
            const int x = syncL + Px(60);
            vr = {x, rowTop, x + Px(72), rowTop + Px(30)};
        }
        DrawLabel(mem, value, vr, g.fontValue, g.theme.text,
                  row < 2 ? centered
                          : (DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                             DT_NOPREFIX));
    }

    // ---- Carte Minuteur d'extinction ----
    {
        const int timerL = L.cardTimer.left + Px(10);
        const int titleRight = L.control[kIdTimer].left - Px(8);
        r = {timerL, L.cardTimer.top + Px(10), titleRight,
             L.cardTimer.top + Px(34)};
        DrawLabel(mem, T(L"Minuteur d'extinction", L"Back-off timer"), r,
                  g.fontCardTitle, g.theme.text, leftEllipsis);
        wchar_t timerSub[200];
        if (g.cfg.timerEnabled && g.engine.lidKnown && g.engine.lidOpen &&
            !g.keyboardHook) {
            wcscpy_s(timerSub,
                     T(L"Hook clavier refusé : extinction automatique suspendue.",
                       L"Keyboard hook refused: automatic back-off suspended."));
        } else if (g.cfg.timerEnabled && g.cfg.mouseActivity) {
            _snwprintf_s(
                timerSub, _TRUNCATE,
                T(L"Éteint après %d s sans frappe ni souris ; rallumé à la frappe.",
                  L"Turns off after %d s without keys or mouse; back on key press."),
                g.cfg.timerSeconds);
        } else if (g.cfg.timerEnabled) {
            _snwprintf_s(
                timerSub, _TRUNCATE,
                T(L"Éteint après %d s sans frappe ; rallumé à la frappe.",
                  L"Turns off after %d s without keys; back on key press."),
                g.cfg.timerSeconds);
        } else {
            wcscpy_s(timerSub, T(L"Désactivé : le clavier reste allumé.",
                                 L"Disabled: keyboard stays on."));
        }
        r = {timerL, L.cardTimer.top + Px(34), titleRight,
             L.cardTimer.top + Px(56)};
        DrawLabel(mem, timerSub, r, g.fontSmall, g.theme.muted, leftEllipsis);

        const int rowTop = L.cardTimer.top + Px(74);
        const RECT& dec = L.control[kIdDelayDec];
        const RECT& inc = L.control[kIdDelayInc];
        r = {timerL, rowTop, dec.left - Px(8), rowTop + Px(30)};
        DrawLabel(mem, T(L"Délai d'inactivité", L"Inactivity delay"), r,
                  g.fontLabel, g.theme.muted, leftEllipsis);
        wchar_t value[16];
        _snwprintf_s(value, _TRUNCATE, L"%d s", g.cfg.timerSeconds);
        RECT vr = {dec.right + Px(4), rowTop, inc.left - Px(4),
                   rowTop + Px(30)};
        DrawLabel(mem, value, vr, g.fontValue, g.theme.text, centered);

        const int mouseTop = L.cardTimer.top + Px(108);
        r = {timerL, mouseTop, L.control[kIdMouseActivity].left - Px(8),
             mouseTop + Px(32)};
        DrawLabel(mem, T(L"La souris compte comme activité",
                         L"Mouse counts as activity"),
                  r, g.fontSmall, g.theme.text, leftEllipsis);
    }

    // ---- Carte Clavier (mode manuel) ----
    {
        const int manualL = L.cardManual.left + Px(10);
        const int titleRight = L.control[kIdManualBase].left - Px(8);
        r = {manualL, L.cardManual.top + Px(12), titleRight,
             L.cardManual.top + Px(36)};
        DrawLabel(mem, T(L"Clavier (mode manuel)", L"Keyboard (manual mode)"),
                  r, g.fontCardTitle, g.theme.text, leftEllipsis);
        r = {manualL, L.cardManual.top + Px(36), titleRight,
             L.cardManual.top + Px(58)};
        DrawLabel(mem, T(L"Utilisé quand le suivi est désactivé.",
                         L"Used when screen sync is disabled."),
                  r, g.fontSmall, g.theme.muted, leftEllipsis);
    }

    // ---- Carte Démarrer avec Windows ----
    {
        const int autoL = L.cardAutostart.left + Px(10);
        const int titleRight = L.control[kIdAutostart].left - Px(8);
        r = {autoL, L.cardAutostart.top + Px(12), titleRight,
             L.cardAutostart.top + Px(36)};
        DrawLabel(mem, T(L"Démarrer avec Windows", L"Start with Windows"), r,
                  g.fontCardTitle, g.theme.text, leftEllipsis);
        r = {autoL, L.cardAutostart.top + Px(36), titleRight,
             L.cardAutostart.top + Px(58)};
        DrawLabel(mem,
                  T(L"Lance l'application en zone de notification.",
                    L"Starts the app in the notification area."),
                  r, g.fontSmall, g.theme.muted, leftEllipsis);
    }

    }
    if (g.currentPage != 0) {
    // ---- Carte Thème ----
    {
        const int themeL = L.cardTheme.left + Px(10);
        const int titleRight = L.control[kIdThemeAuto].left - Px(8);
        r = {themeL, L.cardTheme.top + Px(10), titleRight,
             L.cardTheme.top + Px(34)};
        DrawLabel(mem, T(L"Thème", L"Theme"), r, g.fontCardTitle,
                  g.theme.text, leftEllipsis);
        const wchar_t* themeSubtitle =
            g.themeMode == 1
                ? T(L"Clair (choix manuel)", L"Light (manual choice)")
            : g.themeMode == 2
                ? T(L"Sombre (choix manuel)", L"Dark (manual choice)")
                : T(L"Suit le réglage Windows", L"Follows Windows setting");
        r = {themeL, L.cardTheme.top + Px(34), titleRight,
             L.cardTheme.top + Px(54)};
        DrawLabel(mem, themeSubtitle, r, g.fontSmall, g.theme.muted,
                  leftEllipsis);
    }

    // ---- Carte Langue ----
    {
        const int langL = L.cardLang.left + Px(10);
        const int titleRight = L.control[kIdLangAuto].left - Px(8);
        r = {langL, L.cardLang.top + Px(10), titleRight,
             L.cardLang.top + Px(34)};
        DrawLabel(mem, T(L"Langue", L"Language"), r, g.fontCardTitle,
                  g.theme.text, leftEllipsis);
        const wchar_t* langSubtitle =
            g_langMode == 1   ? T(L"Français (choix manuel)",
                                  L"French (manual choice)")
            : g_langMode == 2 ? T(L"Anglais (choix manuel)",
                                  L"English (manual choice)")
                               : T(L"Suit la langue de Windows",
                                   L"Follows Windows language");
        r = {langL, L.cardLang.top + Px(34), titleRight,
             L.cardLang.top + Px(54)};
        DrawLabel(mem, langSubtitle, r, g.fontSmall, g.theme.muted,
                  leftEllipsis);
    }

    // ---- Carte Paramètres (export / import) ----
    {
        const int paramsL = L.cardParams.left + Px(10);
        const int titleRight = L.control[kIdExport].left - Px(8);
        r = {paramsL, L.cardParams.top + Px(12), titleRight,
             L.cardParams.top + Px(36)};
        DrawLabel(mem, T(L"Paramètres", L"Settings"), r, g.fontCardTitle,
                  g.theme.text, leftEllipsis);
        r = {paramsL, L.cardParams.top + Px(36), titleRight,
             L.cardParams.top + Px(58)};
        DrawLabel(mem, T(L"Exporter ou importer (.ini).",
                         L"Export or import (.ini)."),
                  r, g.fontSmall, g.theme.muted, leftEllipsis);
    }

    }
    if (g.currentPage == 0) {
    // ---- Carte État : grille de 3 colonnes x 2 lignes ----
    {
        const int sx = L.cardState.left + Px(12);
        const int rightEdge = L.cardState.right - Px(12);
        const int colWidth = (rightEdge - sx) / 3;
        const int rowHeight = Px(38);
        const int sy = L.cardState.top + Px(12);

        wchar_t screenText[32] = L"—";
        if (g.engine.screenValid) {
            _snwprintf_s(screenText, _TRUNCATE, L"%d %%",
                         g.engine.screenBrightness);
        }
        const bool lidClosed = g.engine.lidKnown && !g.engine.lidOpen;
        wchar_t kbdText[48];
        COLORREF kbdColor = g.theme.text;
        if (!g.engine.kbdAvailable) {
            wcscpy_s(kbdText, T(L"Indisponible", L"Unavailable"));
            kbdColor = g.theme.muted;
        } else if (lidClosed) {
            wcscpy_s(kbdText, T(L"Suspendu", L"Suspended"));
            kbdColor = g.theme.muted;
        } else if (g.engine.idleOff) {
            wcscpy_s(kbdText, T(L"Éteint (minuteur)", L"Off (timer)"));
        } else if (g.engine.appliedLevel < 0) {
            wcscpy_s(kbdText, L"—");
        } else {
            wcscpy_s(kbdText, kLevelNames[g.engine.appliedLevel]);
        }
        wchar_t timerText[48];
        if (g.cfg.timerEnabled) {
            _snwprintf_s(timerText, _TRUNCATE,
                         T(L"Actif (%d s)", L"Active (%d s)"),
                         g.cfg.timerSeconds);
        } else {
            wcscpy_s(timerText, T(L"Inactif", L"Inactive"));
        }
        struct Item {
            const wchar_t* label;
            std::wstring value;
            COLORREF color;
        };
        const Item items[6] = {
            {T(L"Écran", L"Screen"), screenText,
             g.engine.screenValid ? g.theme.text : g.theme.muted},
            {T(L"Capot", L"Lid"),
             !g.engine.lidKnown ? L"—"
             : g.engine.lidOpen ? T(L"Ouvert", L"Open")
                                : T(L"Fermé", L"Closed"),
             g.engine.lidOpen ? g.theme.text : g.theme.muted},
            {T(L"Clavier", L"Keyboard"), kbdText, kbdColor},
            {T(L"Suivi", L"Sync"),
             g.cfg.syncEnabled ? T(L"Actif", L"Active")
                               : T(L"Inactif", L"Inactive"),
             g.theme.text},
            {T(L"Minuteur", L"Timer"), timerText, g.theme.text},
            {T(L"EnergyDrv clavier", L"EnergyDrv keyboard"),
             g.engine.kbdAvailable ? L"OK"
                                   : T(L"Indisponible", L"Unavailable"),
             g.engine.kbdAvailable ? g.theme.green : g.theme.muted},
        };
        for (int i = 0; i < 6; ++i) {
            const int column = i % 3;
            const int row = i / 3;
            const int x = sx + column * colWidth;
            const int y = sy + row * rowHeight;
            r = {x, y, x + colWidth - Px(10), y + Px(17)};
            DrawLabel(mem, items[i].label, r, g.fontLabel, g.theme.muted,
                      leftEllipsis);
            r = {x, y + Px(17), x + colWidth - Px(10), y + Px(36)};
            DrawLabel(mem, items[i].value, r, g.fontValue, items[i].color,
                      leftEllipsis);
        }
    }

    }
    if (g.currentPage != 0) {
    // ---- Carte Diagnostic ----
    {
        const int diagL = L.cardDiag.left + Px(10);
        const int titleRight = L.cardDiag.right - Px(10);
        r = {diagL, L.cardDiag.top + Px(10), titleRight,
             L.cardDiag.top + Px(34)};
        DrawLabel(mem, T(L"Diagnostic", L"Diagnostics"), r,
                  g.fontCardTitle, g.theme.text, leftEllipsis);
        r = {diagL, L.cardDiag.top + Px(34), titleRight,
             L.cardDiag.top + Px(54)};
        DrawLabel(mem, BuildDiagnosticText(), r, g.fontSmall, g.theme.muted,
                  leftEllipsis);
    }

    // ---- Carte Réinitialiser ----
    {
        const int resetL = L.cardReset.left + Px(10);
        const int titleRight = L.control[kIdReset].left - Px(8);
        r = {resetL, L.cardReset.top + Px(10), titleRight,
             L.cardReset.top + Px(34)};
        DrawLabel(mem, T(L"Réinitialiser", L"Reset"), r, g.fontCardTitle,
                  g.theme.text, leftEllipsis);
        r = {resetL, L.cardReset.top + Px(34), titleRight,
             L.cardReset.top + Px(54)};
        DrawLabel(mem,
                  T(L"Remettre tous les réglages aux valeurs par défaut.",
                    L"Restore all settings to defaults."),
                  r, g.fontSmall, g.theme.muted, leftEllipsis);
    }

    // ---- Carte À propos ----
    {
        const int aboutL = L.cardAbout.left + Px(10);
        const int titleRight = L.control[kIdAbout].left - Px(8);
        r = {aboutL, L.cardAbout.top + Px(12), titleRight,
             L.cardAbout.top + Px(36)};
        DrawLabel(mem, T(L"À propos", L"About"), r, g.fontCardTitle,
                  g.theme.text, leftEllipsis);
        wchar_t versionText[96];
        _snwprintf_s(versionText, _TRUNCATE,
                     T(L"Version %ls — GPL-3.0-or-later",
                       L"Version %ls — GPL-3.0-or-later"),
                     kAppVersion);
        r = {aboutL, L.cardAbout.top + Px(36), titleRight,
             L.cardAbout.top + Px(58)};
        DrawLabel(mem, versionText, r, g.fontSmall, g.theme.muted,
                  leftEllipsis);
    }
    }

    BitBlt(dc, 0, 0, width, height, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

// ---------------------------------------------------------------------------
// Rafraîchissement
// ---------------------------------------------------------------------------
UiState MakeUiState() {
    UiState s;
    s.syncEnabled = g.cfg.syncEnabled ? 1 : 0;
    s.levelLow = g.cfg.levelLow;
    s.levelMid = g.cfg.levelMid;
    s.levelHigh = g.cfg.levelHigh;
    s.threshLow = g.cfg.threshLow;
    s.threshHigh = g.cfg.threshHigh;
    s.timerEnabled = g.cfg.timerEnabled ? 1 : 0;
    s.timerSeconds = g.cfg.timerSeconds;
    s.mouseActivity = g.cfg.mouseActivity ? 1 : 0;
    s.manualLevel = g.cfg.manualLevel;
    s.autostartWanted = g.cfg.autostartWanted ? 1 : 0;
    s.themeMode = g.themeMode;
    s.dark = g.theme.dark ? 1 : 0;
    s.accent = static_cast<int>(g.theme.accentBase & 0xFFFFFF);
    s.kbdAvailable = g.engine.kbdAvailable ? 1 : 0;
    s.screenValid = g.engine.screenValid ? 1 : 0;
    s.screenBrightness = g.engine.screenBrightness;
    s.appliedLevel = g.engine.appliedLevel;
    s.idleOff = g.engine.idleOff ? 1 : 0;
    s.lidOpen = g.engine.lidOpen ? 1 : 0;
    s.lidKnown = g.engine.lidKnown ? 1 : 0;
    s.langMode = g_langMode;
    s.english = g_english ? 1 : 0;
    s.keyboardHook = g.keyboardHook ? 1 : 0;
    s.wmiState = g_wmi.eventHealthy() ? 2 : (g_wmi.ready() ? 1 : 0);
    s.lastError = static_cast<int>(g_lastError);
    return s;
}

void InvalidateAllControls() {
    if (!g.window) {
        return;
    }
    InvalidateRect(g.window, nullptr, FALSE);
    for (int id = 0; id < kIdMax; ++id) {
        if (g.controls[id]) {
            InvalidateRect(g.controls[id], nullptr, TRUE);
        }
    }
}

NamesState MakeNamesState() {
    NamesState s;
    s.syncEnabled = g.cfg.syncEnabled ? 1 : 0;
    s.timerEnabled = g.cfg.timerEnabled ? 1 : 0;
    s.mouseActivity = g.cfg.mouseActivity ? 1 : 0;
    s.autostartWanted = g.cfg.autostartWanted ? 1 : 0;
    s.english = g_english ? 1 : 0;
    return s;
}

void Refresh(bool forceGui) {
    if (!g.window) {
        return;
    }
    // Comparaison d'entiers sans allocation : coût quasi nul à chaque tick.
    const UiState state = MakeUiState();
    if (g.hasLastState && state == g.lastState) {
        return;
    }
    const UiState previous = g.lastState;
    const bool firstState = !g.hasLastState;
    g.hasLastState = true;
    g.lastState = state;

    EnsureTrayIcon();
    UpdateTrayTip();

    // Fenêtre cachée ou interface non créée : pas de travail GDI/USER.
    if (!g.guiCreated || (!forceGui && !IsWindowVisible(g.window))) {
        return;
    }

    // Les noms accessibles et le titre ne dépendent ni de la luminosité ni des
    // valeurs numériques : ne les reconstruire que lorsque nécessaire.
    const NamesState names = MakeNamesState();
    const bool namesChanged = !g.hasNamesState || !(names == g.lastNamesState);
    if (namesChanged) {
        auto setControlName = [](int id, const std::wstring& name) {
            HWND ctl = g.controls[id];
            if (!ctl) {
                return;
            }
            wchar_t old[200];
            if (GetWindowTextW(ctl, old, 200) == 0 || name != old) {
                SetWindowTextW(ctl, name.c_str());
            }
        };
        auto setSwitchName = [&](int id, const wchar_t* fr,
                                 const wchar_t* en, bool on) {
            std::wstring name = T(fr, en);
            name += on ? T(L" (activé)", L" (on)")
                       : T(L" (désactivé)", L" (off)");
            setControlName(id, name);
        };
        setSwitchName(kIdSync, L"Suivi écran → clavier",
                      L"Screen → keyboard sync", g.cfg.syncEnabled);
        setSwitchName(kIdTimer, L"Minuteur d'extinction", L"Back-off timer",
                      g.cfg.timerEnabled);
        setSwitchName(kIdMouseActivity, L"La souris compte comme activité",
                      L"Mouse counts as activity", g.cfg.mouseActivity);
        setSwitchName(kIdAutostart, L"Démarrer avec Windows",
                      L"Start with Windows", g.cfg.autostartWanted);
        setControlName(kIdThemeAuto, T(L"Thème auto", L"Theme auto"));
        setControlName(kIdThemeLight, T(L"Thème clair", L"Theme light"));
        setControlName(kIdThemeDark, T(L"Thème sombre", L"Theme dark"));
        setControlName(kIdLangAuto, T(L"Langue auto", L"Language auto"));
        setControlName(kIdLangFr, T(L"Langue française", L"French language"));
        setControlName(kIdLangEn, T(L"Langue anglaise", L"English language"));
        setControlName(kIdBrightDec, T(L"Diminuer la luminosité de l'écran",
                                       L"Decrease screen brightness"));
        setControlName(kIdBrightInc, T(L"Augmenter la luminosité de l'écran",
                                       L"Increase screen brightness"));
        setControlName(kIdT1Dec, T(L"Diminuer le seuil bas",
                                   L"Decrease low threshold"));
        setControlName(kIdT1Inc, T(L"Augmenter le seuil bas",
                                   L"Increase low threshold"));
        setControlName(kIdT2Dec, T(L"Diminuer le seuil haut",
                                   L"Decrease high threshold"));
        setControlName(kIdT2Inc, T(L"Augmenter le seuil haut",
                                   L"Increase high threshold"));
        setControlName(kIdDelayDec, T(L"Diminuer le délai d'inactivité",
                                      L"Decrease inactivity delay"));
        setControlName(kIdDelayInc, T(L"Augmenter le délai d'inactivité",
                                      L"Increase inactivity delay"));
        setControlName(kIdManualBase,
                       T(L"Clavier éteint (mode manuel)",
                         L"Keyboard off (manual mode)"));
        setControlName(kIdManualBase + 1,
                       T(L"Niveau 1 (mode manuel)", L"Level 1 (manual mode)"));
        setControlName(kIdManualBase + 2,
                       T(L"Niveau 2 (mode manuel)", L"Level 2 (manual mode)"));
        const wchar_t* rowNamesFr[3] = {L"Écran bas", L"Écran moyen",
                                        L"Écran haut"};
        const wchar_t* rowNamesEn[3] = {L"Low screen", L"Middle screen",
                                        L"High screen"};
        const wchar_t* lvlNamesFr[3] = {L"éteint", L"niveau 1", L"niveau 2"};
        const wchar_t* lvlNamesEn[3] = {L"off", L"level 1", L"level 2"};
        for (int row = 0; row < 3; ++row) {
            for (int level = 0; level < 3; ++level) {
                std::wstring name = T(rowNamesFr[row], rowNamesEn[row]);
                name += L" : ";
                name += T(lvlNamesFr[level], lvlNamesEn[level]);
                setControlName(kIdMapBase + row * 3 + level, name);
            }
        }
        setControlName(kIdExport,
                       T(L"Exporter les paramètres", L"Export settings"));
        setControlName(kIdImport,
                       T(L"Importer les paramètres", L"Import settings"));
        setControlName(kIdReset, T(L"Réinitialiser les paramètres",
                                   L"Reset settings"));
        setControlName(kIdAbout, T(L"À propos de KeyBacklight Sync",
                                   L"About KeyBacklight Sync"));
        setControlName(kIdPageMain,
                       T(L"Réglages principaux", L"Main settings"));
        setControlName(kIdPageAdvanced,
                       T(L"Réglages secondaires", L"Other settings"));
        wchar_t title[128];
        FormatWindowTitle(title, _countof(title));
        SetWindowTextW(g.window, title);
        g.lastNamesState = names;
        g.hasNamesState = true;
    }
    const bool controlsChanged =
        firstState || namesChanged ||
        previous.levelLow != state.levelLow ||
        previous.levelMid != state.levelMid ||
        previous.levelHigh != state.levelHigh ||
        previous.manualLevel != state.manualLevel ||
        previous.syncEnabled != state.syncEnabled ||
        previous.timerEnabled != state.timerEnabled ||
        previous.mouseActivity != state.mouseActivity ||
        previous.autostartWanted != state.autostartWanted ||
        previous.themeMode != state.themeMode || previous.dark != state.dark ||
        previous.accent != state.accent || previous.langMode != state.langMode;
    if (controlsChanged) {
        InvalidateAllControls();
    } else {
        InvalidateRect(g.window, nullptr, FALSE);
    }
}

void RefreshTheme() {
    if (!ComputeTheme() || !g.window || !g.guiCreated) {
        return;
    }
    ApplyDarkTitleBar(g.window);
    g.hasLastState = false;
    Refresh();
}

// ---------------------------------------------------------------------------
// Polices et contrôles
// ---------------------------------------------------------------------------
HFONT MakeFont(int pixelHeight, int weight, const wchar_t* face) {
    return CreateFontW(-pixelHeight, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

void CreateAppFonts() {
    g.fontCardTitle = MakeFont(Px(16), 600, L"Segoe UI");
    g.fontSmall = MakeFont(Px(13), 400, L"Segoe UI");
    g.fontLabel = MakeFont(Px(12), 400, L"Segoe UI");
    g.fontValue = MakeFont(Px(14), 600, L"Segoe UI");
    g.fontSegment = MakeFont(Px(13), 600, L"Segoe UI");
}

void DeleteAppFonts() {
    for (HFONT* font : {&g.fontCardTitle, &g.fontSmall, &g.fontLabel,
                        &g.fontValue, &g.fontSegment}) {
        if (*font) {
            DeleteObject(*font);
            *font = nullptr;
        }
    }
}

void RecreateAppFonts() {
    const HFONT oldFonts[] = {g.fontCardTitle, g.fontSmall, g.fontLabel,
                              g.fontValue, g.fontSegment};
    g.fontCardTitle = g.fontSmall = g.fontLabel = g.fontValue = g.fontSegment =
        nullptr;
    CreateAppFonts();
    for (HFONT font : oldFonts) {
        if (font) {
            DeleteObject(font);
        }
    }
    InvalidateAllControls();
}

LRESULT CALLBACK ButtonSubclassProc(HWND hwnd, UINT msg, WPARAM wParam,
                                    LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (msg == WM_ERASEBKGND) {
        return 1;  // pas de fond système avant le dessin owner-draw
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

HWND MakeButton(HINSTANCE inst, HWND parent, int id, const wchar_t* name) {
    HWND button = CreateWindowExW(
        0, L"BUTTON", name,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 0, 0, parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
    if (button) {
        SetWindowSubclass(button, ButtonSubclassProc, 1, 0);
    }
    return button;
}

void CreateControls(HWND hwnd) {
    HINSTANCE inst = reinterpret_cast<HINSTANCE>(
        GetWindowLongPtrW(hwnd, GWLP_HINSTANCE));
    struct Def {
        int id;
        const wchar_t* name;
    };
    const Def defs[] = {
        {kIdSync, L"Suivi écran → clavier"},
        {kIdTimer, L"Minuteur d'extinction"},
        {kIdMouseActivity, L"La souris compte comme activité"},
        {kIdAutostart, L"Démarrer avec Windows"},
        {kIdThemeAuto, L"Thème auto"},
        {kIdThemeLight, L"Thème clair"},
        {kIdThemeDark, L"Thème sombre"},
        {kIdBrightDec, L"Diminuer la luminosité de l'écran"},
        {kIdBrightInc, L"Augmenter la luminosité de l'écran"},
        {kIdT1Dec, L"Diminuer le seuil bas"},
        {kIdT1Inc, L"Augmenter le seuil bas"},
        {kIdT2Dec, L"Diminuer le seuil haut"},
        {kIdT2Inc, L"Augmenter le seuil haut"},
        {kIdDelayDec, L"Diminuer le délai d'inactivité"},
        {kIdDelayInc, L"Augmenter le délai d'inactivité"},
        {kIdManualBase, L"Clavier éteint (mode manuel)"},
        {kIdManualBase + 1, L"Niveau 1 (mode manuel)"},
        {kIdManualBase + 2, L"Niveau 2 (mode manuel)"},
        {kIdMapBase, L"Écran bas : éteint"},
        {kIdMapBase + 1, L"Écran bas : niveau 1"},
        {kIdMapBase + 2, L"Écran bas : niveau 2"},
        {kIdMapBase + 3, L"Écran moyen : éteint"},
        {kIdMapBase + 4, L"Écran moyen : niveau 1"},
        {kIdMapBase + 5, L"Écran moyen : niveau 2"},
        {kIdMapBase + 6, L"Écran haut : éteint"},
        {kIdMapBase + 7, L"Écran haut : niveau 1"},
        {kIdMapBase + 8, L"Écran haut : niveau 2"},
        {kIdExport, L"Exporter les paramètres"},
        {kIdImport, L"Importer les paramètres"},
        {kIdLangAuto, T(L"Langue auto", L"Language auto")},
        {kIdLangFr, T(L"Langue française", L"French language")},
        {kIdLangEn, T(L"Langue anglaise", L"English language")},
        {kIdReset, L"Réinitialiser…"},
        {kIdAbout, L"À propos…"},
        {kIdPageMain, T(L"Réglages principaux", L"Main settings")},
        {kIdPageAdvanced, T(L"Réglages secondaires", L"Other settings")},
    };
    for (const Def& def : defs) {
        g.controls[def.id] = MakeButton(inst, hwnd, def.id, def.name);
    }
}

void Layout(int width, int height) {
    if (!g.window) {
        return;
    }
    const LayoutRects L = ComputeLayout(width, height);
    int count = 0;
    for (int id = 0; id < kIdMax; ++id) {
        if (g.controls[id]) {
            ++count;
        }
    }
    HDWP hdwp = BeginDeferWindowPos(count);
    for (int id = 0; id < kIdMax; ++id) {
        HWND ctl = g.controls[id];
        if (!ctl) {
            continue;
        }
        const RECT& r = L.control[id];
        const int w = r.right - r.left;
        const int h = r.bottom - r.top;
        const bool ctlVisible =
            (GetWindowLongW(ctl, GWL_STYLE) & WS_VISIBLE) != 0;
        if (w <= 0 || h <= 0) {
            if (ctlVisible) {
                ShowWindow(ctl, SW_HIDE);
            }
            continue;
        }
        if (!ctlVisible) {
            ShowWindow(ctl, SW_SHOWNA);
        }
        if (hdwp) {
            hdwp = DeferWindowPos(hdwp, ctl, nullptr, r.left, r.top, w, h,
                                  SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
        } else {
            SetWindowPos(ctl, nullptr, r.left, r.top, w, h,
                         SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
        }
    }
    if (hdwp) {
        EndDeferWindowPos(hdwp);
    }
    // Un seul passage de peinture pour la fenêtre et tous ses contrôles.
    RedrawWindow(g.window, nullptr, nullptr,
                 RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE);
}

int LayoutContentHeight() {
    return Px(g.currentPage == 0 ? kContentHeightMain
                                 : kContentHeightAdvanced);
}

void UpdateScrollBar(HWND hwnd, int clientH) {
    const int contentH = LayoutContentHeight();
    const int maxScroll = max(0, contentH - clientH);
    g.scrollY = ClampInt(g.scrollY, 0, maxScroll);
    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = max(1, contentH - 1);
    si.nPage = static_cast<UINT>(max(1, clientH));
    si.nPos = g.scrollY;
    SetScrollInfo(hwnd, SB_VERT, &si, TRUE);
}

void ScrollTo(HWND hwnd, int pos) {
    RECT client;
    GetClientRect(hwnd, &client);
    const int maxScroll =
        max(0, LayoutContentHeight() - static_cast<int>(client.bottom));
    pos = ClampInt(pos, 0, maxScroll);
    if (pos == g.scrollY) {
        return;
    }
    g.scrollY = pos;
    UpdateScrollBar(hwnd, client.bottom);
    Layout(client.right, client.bottom);
}

// Création paresseuse de l'interface : en démarrage en zone de notification
// (--tray), polices, brosse et les 32 contrôles ne sont créés qu'à la première
// ouverture de la fenêtre.
void EnsureGuiCreated() {
    if (g.guiCreated || !g.window) {
        return;
    }
    g.guiCreated = true;
    CreateAppFonts();
    CreateControls(g.window);
    ApplyDarkTitleBar(g.window);
    RECT client;
    GetClientRect(g.window, &client);
    UpdateScrollBar(g.window, client.bottom);
    Layout(client.right, client.bottom);
    g.hasLastState = false;
    g.hasNamesState = false;
    Refresh();
}

// Libère polices et contrôles enfant quand la fenêtre passe en tray.
void DestroyGui() {
    if (!g.window) {
        return;
    }
    for (int id = 0; id < kIdMax; ++id) {
        if (g.controls[id]) {
            DestroyWindow(g.controls[id]);
            g.controls[id] = nullptr;
        }
    }
    DeleteAppFonts();
    g.guiCreated = false;
    g.hasLastState = false;
    g.hasNamesState = false;
    g.scrollY = 0;
}


}  // namespace kbs
