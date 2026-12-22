// SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "KeyBacklightSync.h"
#include <windowsx.h>

namespace kbs {
// ---------------------------------------------------------------------------
// Commandes
// ---------------------------------------------------------------------------
void InitSettingsFileDialog(OPENFILENAMEW& ofn, wchar_t* path,
                            const wchar_t* title, const wchar_t* filter,
                            DWORD flags) {
    ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g.window;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"ini";
    ofn.lpstrTitle = title;
    ofn.Flags = flags;
}

HWND MakeOwnerDrawButton(HINSTANCE inst, HWND parent, int id,
                         const wchar_t* text, const RECT& rc) {
    HWND button = CreateWindowExW(
        0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, rc.left, rc.top,
        rc.right - rc.left, rc.bottom - rc.top, parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
    if (button) {
        SetWindowSubclass(button, ButtonSubclassProc, 1, 0);
    }
    return button;
}

void OnExportClicked() {
    wchar_t path[MAX_PATH] = L"KeyBacklightSync.ini";
    OPENFILENAMEW ofn{};
    InitSettingsFileDialog(
        ofn, path, T(L"Exporter les paramètres", L"Export settings"),
        T(L"Paramètres KeyBacklight Sync (*.ini)\0*.ini\0Tous les fichiers (*.*)\0*.*\0",
          L"KeyBacklight Sync settings (*.ini)\0*.ini\0All files (*.*)\0*.*\0"),
        OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER |
            OFN_NOCHANGEDIR);
    if (!GetSaveFileNameW(&ofn)) {
        return;
    }
    std::wstring error;
    if (!ExportSettingsFile(path, error)) {
        ShowThemedMessage(g.window, error, true);
        return;
    }
    const std::wstring message =
        T(L"Paramètres exportés vers :\n", L"Settings exported to:\n") +
        std::wstring(path);
    ShowThemedMessage(g.window, message, false);
}

constexpr wchar_t kImportWindowClass[] = L"KeyBacklightSyncImportWindow";


void DrawImportCheckRow(HDC dc, const RECT& rc, const wchar_t* text,
                        bool checked, bool focus) {
    Graphics graphics(dc);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
    SolidBrush background(GdiColor(g.theme.bg));
    graphics.FillRectangle(&background, static_cast<INT>(rc.left),
                           static_cast<INT>(rc.top),
                           static_cast<INT>(rc.right - rc.left),
                           static_cast<INT>(rc.bottom - rc.top));
    const int box = Px(18);
    const int bx = rc.left + Px(2);
    const int by = rc.top + (rc.bottom - rc.top - box) / 2;
    GraphicsPath path;
    AddRoundRect(path, static_cast<REAL>(bx) + 0.5f,
                 static_cast<REAL>(by) + 0.5f,
                 static_cast<REAL>(box - 1), static_cast<REAL>(box - 1),
                 static_cast<REAL>(Px(4)));
    if (checked) {
        SolidBrush fill(GdiColor(g.theme.accent));
        graphics.FillPath(&fill, &path);
        Pen check(GdiColor(g.theme.onAccent), static_cast<REAL>(Px(2)));
        check.SetStartCap(LineCapRound);
        check.SetEndCap(LineCapRound);
        check.SetLineJoin(LineJoinRound);
        PointF points[3] = {
            PointF(static_cast<REAL>(bx) + box * 0.24f,
                   static_cast<REAL>(by) + box * 0.52f),
            PointF(static_cast<REAL>(bx) + box * 0.43f,
                   static_cast<REAL>(by) + box * 0.72f),
            PointF(static_cast<REAL>(bx) + box * 0.78f,
                   static_cast<REAL>(by) + box * 0.28f)};
        graphics.DrawLines(&check, points, 3);
    } else {
        SolidBrush fill(GdiColor(g.theme.card));
        graphics.FillPath(&fill, &path);
        Pen pen(GdiColor(g.theme.muted), 1.3f);
        graphics.DrawPath(&pen, &path);
    }
    if (focus) {
        GraphicsPath ring;
        AddRoundRect(ring, static_cast<REAL>(rc.left) + 0.5f,
                     static_cast<REAL>(rc.top) + 0.5f,
                     static_cast<REAL>(rc.right - rc.left - 1),
                     static_cast<REAL>(rc.bottom - rc.top - 1),
                     static_cast<REAL>(Px(5)));
        Pen ringPen(GdiColor(g.theme.accent), 1.5f);
        graphics.DrawPath(&ringPen, &ring);
    }
    HGDIOBJ old = SelectObject(dc, g.fontSmall);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, g.theme.text);
    RECT tr = {bx + box + Px(9), rc.top, rc.right - Px(2), rc.bottom};
    DrawTextW(dc, text, -1, &tr,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX |
                  DT_END_ELLIPSIS);
    SelectObject(dc, old);
}

void DrawDialogButton(HDC dc, const RECT& rc, const wchar_t* text,
                      bool primary, bool focus) {
    Graphics graphics(dc);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
    SolidBrush background(GdiColor(g.theme.bg));
    graphics.FillRectangle(&background, static_cast<INT>(rc.left),
                           static_cast<INT>(rc.top),
                           static_cast<INT>(rc.right - rc.left),
                           static_cast<INT>(rc.bottom - rc.top));
    GraphicsPath path;
    AddRoundRect(path, static_cast<REAL>(rc.left) + 0.5f,
                 static_cast<REAL>(rc.top) + 0.5f,
                 static_cast<REAL>(rc.right - rc.left - 1),
                 static_cast<REAL>(rc.bottom - rc.top - 1),
                 static_cast<REAL>(Px(6)));
    if (primary) {
        SolidBrush fill(GdiColor(g.theme.accent));
        graphics.FillPath(&fill, &path);
    } else {
        SolidBrush fill(GdiColor(g.theme.card));
        graphics.FillPath(&fill, &path);
        Pen border(GdiColor(g.theme.border), 1.0f);
        graphics.DrawPath(&border, &path);
    }
    if (focus) {
        Pen ring(GdiColor(primary ? g.theme.onAccent : g.theme.accent), 1.5f);
        graphics.DrawPath(&ring, &path);
    }
    HGDIOBJ old = SelectObject(dc, g.fontSegment);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, primary ? g.theme.onAccent : g.theme.text);
    RECT tr = rc;
    DrawTextW(dc, text, -1, &tr,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
}

int ImportDialogClientHeight(const ImportDialogContext& ctx) {
    const int rowH = Px(28);
    return Px(62) + ctx.rowCount * rowH + Px(2) + Px(18) + Px(30) + Px(14);
}

void LayoutImportDialog(ImportDialogContext& ctx, int width) {
    const int margin = Px(14);
    const int contentW = width - 2 * margin;
    const int rowH = Px(28);
    ctx.infoY = Px(12);
    ctx.fileY = Px(32);
    ctx.rowsTop = Px(62);
    ctx.buttonsH = Px(30);
    ctx.warningY = ctx.rowsTop + ctx.rowCount * rowH + Px(2);
    ctx.buttonsY = ctx.warningY + Px(18);
    for (int r = 0; r < ctx.rowCount; ++r) {
        ctx.checkRects[r] = {margin, ctx.rowsTop + r * rowH,
                             margin + contentW,
                             ctx.rowsTop + (r + 1) * rowH};
    }
    const int toggleW = Px(110);
    const int okW = Px(172);
    const int cancelW = Px(90);
    const int gap = Px(8);
    ctx.toggleRect = {margin, ctx.buttonsY, margin + toggleW,
                      ctx.buttonsY + ctx.buttonsH};
    ctx.cancelRect = {margin + contentW - cancelW, ctx.buttonsY,
                      margin + contentW, ctx.buttonsY + ctx.buttonsH};
    ctx.okRect = {ctx.cancelRect.left - gap - okW, ctx.buttonsY,
                  ctx.cancelRect.left - gap, ctx.buttonsY + ctx.buttonsH};
}

LRESULT CALLBACK ImportWndProc(HWND hwnd, UINT msg, WPARAM wParam,
                               LPARAM lParam) {
    auto* ctx = reinterpret_cast<ImportDialogContext*>(
        GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        ctx = reinterpret_cast<ImportDialogContext*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(ctx));
        HINSTANCE inst = cs->hInstance;
        RECT client;
        GetClientRect(hwnd, &client);
        LayoutImportDialog(*ctx, client.right);
        for (int r = 0; r < ctx->rowCount; ++r) {
            const RECT& rc = ctx->checkRects[r];
            const int key = ctx->rowKey[r];
            const std::wstring name =
                std::wstring(kSettingLabels[key]) + L" [" +
                kSettingKeyNames[key] + L"] : " +
                FormatSettingValue(key, ctx->preview.currentValue[key]) +
                L" → " +
                FormatSettingValue(key, ctx->preview.newValue[key]);
            ctx->checks[r] = MakeOwnerDrawButton(
                inst, hwnd, IDC_IMPORT_ROW_BASE + r, name.c_str(), rc);
        }
        ctx->toggle = MakeOwnerDrawButton(
            inst, hwnd, IDC_IMPORT_TOGGLE,
            T(L"Tout décocher", L"Deselect all"), ctx->toggleRect);
        MakeOwnerDrawButton(
            inst, hwnd, IDOK,
            T(L"Importer la sélection", L"Import selected"), ctx->okRect);
        MakeOwnerDrawButton(inst, hwnd, IDCANCEL, T(L"Annuler", L"Cancel"),
                            ctx->cancelRect);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT client;
        GetClientRect(hwnd, &client);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bitmap =
            CreateCompatibleBitmap(dc, client.right, client.bottom);
        HGDIOBJ oldBitmap = SelectObject(mem, bitmap);
        {
            Graphics graphics(mem);
            graphics.SetSmoothingMode(SmoothingModeAntiAlias);
            graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
            SolidBrush bg(GdiColor(g.theme.bg));
            graphics.FillRectangle(&bg, 0, 0, client.right, client.bottom);
        }
        if (ctx) {
            const UINT left = DT_LEFT | DT_VCENTER | DT_SINGLELINE |
                              DT_NOPREFIX | DT_END_ELLIPSIS;
            RECT r = {Px(14), ctx->infoY, client.right - Px(14),
                      ctx->infoY + Px(20)};
            DrawLabel(mem,
                      T(L"Cochez les paramètres à importer (actuel → nouveau) :",
                        L"Select the settings to import (current → new):"),
                      r, g.fontSmall, g.theme.text, left);
            r = {Px(14), ctx->fileY, client.right - Px(14),
                 ctx->fileY + Px(20)};
            DrawLabel(mem, T(L"Fichier : ", L"File: ") + ctx->path, r,
                      g.fontLabel, g.theme.muted, left);
            if (ctx->warning) {
                r = {Px(14), ctx->warningY, client.right - Px(14),
                     ctx->warningY + Px(18)};
                const COLORREF warnColor =
                    g.theme.dark ? RGB(255, 150, 150) : RGB(168, 20, 20);
                DrawLabel(mem,
                          T(L"Sélectionnez au moins un paramètre à importer.",
                            L"Select at least one setting to import."),
                          r, g.fontSmall, warnColor, left);
            }
        }
        BitBlt(dc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DRAWITEM: {
        auto* item = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (!ctx) {
            return FALSE;
        }
        const bool focus = (item->itemState & ODS_FOCUS) != 0;
        const int id = static_cast<int>(item->CtlID);
        if (id >= IDC_IMPORT_ROW_BASE &&
            id < IDC_IMPORT_ROW_BASE + ctx->rowCount) {
            const int row = id - IDC_IMPORT_ROW_BASE;
            const int key = ctx->rowKey[row];
            const std::wstring text =
                std::wstring(kSettingLabels[key]) + L" [" +
                kSettingKeyNames[key] + L"] : " +
                FormatSettingValue(key, ctx->preview.currentValue[key]) +
                L" → " + FormatSettingValue(key, ctx->preview.newValue[key]);
            DrawImportCheckRow(item->hDC, item->rcItem, text.c_str(),
                               ctx->rowChecked[row], focus);
            return TRUE;
        }
        if (id == IDC_IMPORT_TOGGLE) {
            DrawDialogButton(
                item->hDC, item->rcItem,
                ctx->allChecked ? T(L"Tout décocher", L"Deselect all")
                                : T(L"Tout cocher", L"Select all"),
                false, focus);
            return TRUE;
        }
        if (id == IDOK) {
            DrawDialogButton(item->hDC, item->rcItem,
                             T(L"Importer la sélection", L"Import selected"),
                             true, focus);
            return TRUE;
        }
        if (id == IDCANCEL) {
            DrawDialogButton(item->hDC, item->rcItem,
                             T(L"Annuler", L"Cancel"), false, focus);
            return TRUE;
        }
        return FALSE;
    }
    case WM_COMMAND: {
        if (!ctx) {
            return 0;
        }
        const int id = LOWORD(wParam);
        const int code = HIWORD(wParam);
        if (code != BN_CLICKED) {
            return 0;
        }
        if (id == IDCANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }
        if (id >= IDC_IMPORT_ROW_BASE &&
            id < IDC_IMPORT_ROW_BASE + ctx->rowCount) {
            const int row = id - IDC_IMPORT_ROW_BASE;
            ctx->rowChecked[row] = !ctx->rowChecked[row];
            const int key = ctx->rowKey[row];
            if (key == kSetThreshLow || key == kSetThreshHigh) {
                const int otherKey = key == kSetThreshLow ? kSetThreshHigh
                                                          : kSetThreshLow;
                for (int r = 0; r < ctx->rowCount; ++r) {
                    if (ctx->rowKey[r] == otherKey) {
                        ctx->rowChecked[r] = ctx->rowChecked[row];
                        if (ctx->checks[r]) {
                            InvalidateRect(ctx->checks[r], nullptr, TRUE);
                        }
                    }
                }
            }
            ctx->allChecked = true;
            for (int r = 0; r < ctx->rowCount; ++r) {
                if (!ctx->rowChecked[r]) {
                    ctx->allChecked = false;
                }
            }
            if (ctx->warning) {
                ctx->warning = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (ctx->checks[row]) {
                InvalidateRect(ctx->checks[row], nullptr, TRUE);
            }
            if (ctx->toggle) {
                InvalidateRect(ctx->toggle, nullptr, TRUE);
            }
            return 0;
        }
        if (id == IDC_IMPORT_TOGGLE) {
            ctx->allChecked = !ctx->allChecked;
            for (int r = 0; r < ctx->rowCount; ++r) {
                ctx->rowChecked[r] = ctx->allChecked;
                if (ctx->checks[r]) {
                    InvalidateRect(ctx->checks[r], nullptr, TRUE);
                }
            }
            if (ctx->toggle) {
                InvalidateRect(ctx->toggle, nullptr, TRUE);
            }
            return 0;
        }
        if (id == IDOK) {
            bool any = false;
            for (int r = 0; r < ctx->rowCount; ++r) {
                any = any || ctx->rowChecked[r];
            }
            if (!any) {
                ctx->warning = true;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            ctx->accepted = true;
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            DestroyWindow(hwnd);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_NCDESTROY:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

constexpr wchar_t kMessageWindowClass[] = L"KeyBacklightSyncMessageWindow";


void PaintThemedMessage(HWND hwnd, ThemedMessageContext& ctx) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT client;
    GetClientRect(hwnd, &client);
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, client.right, client.bottom);
    HGDIOBJ oldBitmap = SelectObject(mem, bitmap);
    {
        Graphics graphics(mem);
        SolidBrush bg(GdiColor(g.theme.bg));
        graphics.FillRectangle(&bg, 0, 0, client.right, client.bottom);
    }
    const int margin = Px(18);
    RECT textRect = {margin, margin, client.right - margin,
                     ctx.okRect.top - Px(12)};
    HGDIOBJ oldFont = SelectObject(mem, g.fontSmall);
    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, ctx.error
                          ? (g.theme.dark ? RGB(255, 150, 150) : RGB(168, 20, 20))
                          : g.theme.text);
    DrawTextW(mem, ctx.message.c_str(), -1, &textRect,
              DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(mem, oldFont);
    BitBlt(dc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

LRESULT CALLBACK MessageWndProc(HWND hwnd, UINT msg, WPARAM wParam,
                                LPARAM lParam) {
    auto* ctx = reinterpret_cast<ThemedMessageContext*>(
        GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        ctx = reinterpret_cast<ThemedMessageContext*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(ctx));
        MakeOwnerDrawButton(cs->hInstance, hwnd, IDOK, L"OK", ctx->okRect);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        if (ctx) {
            PaintThemedMessage(hwnd, *ctx);
        }
        return 0;
    case WM_DRAWITEM: {
        auto* item = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (!ctx) {
            return FALSE;
        }
        const bool focus = (item->itemState & ODS_FOCUS) != 0;
        if (item->CtlID == IDOK) {
            DrawDialogButton(item->hDC, item->rcItem, L"OK", true, focus);
            return TRUE;
        }
        return FALSE;
    }
    case WM_COMMAND: {
        if (!ctx) {
            return 0;
        }
        const int id = LOWORD(wParam);
        if (id == IDOK || id == IDCANCEL) {
            DestroyWindow(hwnd);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE || wParam == VK_RETURN) {
            DestroyWindow(hwnd);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_NCDESTROY:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}


AdjustWindowRectExForDpiFn GetAdjustForDpi() {
    static AdjustWindowRectExForDpiFn fn = []() {
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        return user32 ? reinterpret_cast<AdjustWindowRectExForDpiFn>(
                            GetProcAddress(user32, "AdjustWindowRectExForDpi"))
                      : nullptr;
    }();
    return fn;
}

void ComputePopupPlacement(HWND owner, int clientW, int clientH, DWORD style,
                           DWORD exStyle, int& x, int& y, int& outerW,
                           int& outerH) {
    RECT wr = {0, 0, clientW, clientH};
    if (const auto adjust = GetAdjustForDpi()) {
        adjust(&wr, style, FALSE, exStyle, static_cast<UINT>(g.dpi));
    } else {
        AdjustWindowRectEx(&wr, style, FALSE, exStyle);
    }
    outerW = wr.right - wr.left;
    outerH = wr.bottom - wr.top;
    RECT ownerRect{};
    GetWindowRect(owner, &ownerRect);
    x = ownerRect.left + ((ownerRect.right - ownerRect.left) - outerW) / 2;
    y = ownerRect.top + ((ownerRect.bottom - ownerRect.top) - outerH) / 2;
    RECT work{};
    HMONITOR monitor = MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST);
    if (MonitorWorkArea(monitor, work)) {
        if (x < work.left) {
            x = work.left;
        } else if (x + outerW > work.right) {
            x = work.right - outerW;
        }
        if (y < work.top) {
            y = work.top;
        } else if (y + outerH > work.bottom) {
            y = work.bottom - outerH;
        }
    }
}

void RunModalPopup(HWND popup, HWND owner) {
    DWORD corner = 2;  // DWMWCP_ROUND
    SetDwmAttribute(popup, 33, &corner, sizeof(corner));
    ApplyDarkTitleBar(popup);
    EnableWindow(owner, FALSE);
    ShowWindow(popup, SW_SHOW);
    UpdateWindow(popup);
    SetForegroundWindow(popup);
    MSG msg{};
    bool quit = false;
    for (;;) {
        if (!IsWindow(popup)) {
            break;
        }
        const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
        if (got <= 0) {
            if (got == 0) {
                quit = true;
            }
            break;
        }
        if (!IsDialogMessageW(popup, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    if (quit) {
        PostQuitMessage(static_cast<int>(msg.wParam));
    }
}

// Message modal dessiné avec le thème courant (remplace MessageBox pour
// l'export / l'import).
void ShowThemedMessage(HWND owner, const std::wstring& message, bool error,
                       const wchar_t* title) {
    HINSTANCE inst = reinterpret_cast<HINSTANCE>(
        GetWindowLongPtrW(owner, GWLP_HINSTANCE));
    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = MessageWndProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kMessageWindowClass;
        if (!RegisterClassExW(&wc) &&
            GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            return;
        }
        classRegistered = true;
    }
    const int margin = Px(18);
    const int clientW = Px(500);
    const int contentW = clientW - 2 * margin;
    int textH = Px(20);
    HDC dc = GetDC(owner);
    if (dc) {
        HGDIOBJ oldFont = SelectObject(dc, g.fontSmall);
        RECT calc = {0, 0, contentW, 0};
        DrawTextW(dc, message.c_str(), -1, &calc,
                  DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
        SelectObject(dc, oldFont);
        ReleaseDC(owner, dc);
        if (calc.bottom > 0) {
            textH = calc.bottom;
        }
    }
    const int buttonW = Px(90);
    const int buttonH = Px(30);
    const int buttonY = margin + textH + Px(16);
    const int clientH = buttonY + buttonH + margin;
    ThemedMessageContext ctx;
    ctx.message = message;
    ctx.error = error;
    ctx.okRect = {clientW - margin - buttonW, buttonY, clientW - margin,
                  buttonY + buttonH};
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    const DWORD exStyle = WS_EX_DLGMODALFRAME;
    int x = 0, y = 0, outerW = 0, outerH = 0;
    ComputePopupPlacement(owner, clientW, clientH, style, exStyle, x, y,
                          outerW, outerH);
    const wchar_t* popupTitle =
        title ? title
              : (error ? T(L"KeyBacklight Sync — Erreur",
                           L"KeyBacklight Sync — Error")
                       : L"KeyBacklight Sync");
    HWND popup = CreateWindowExW(
        exStyle, kMessageWindowClass, popupTitle, style, x, y, outerW, outerH,
        owner, nullptr, inst, &ctx);
    if (!popup) {
        return;
    }
    RunModalPopup(popup, owner);
}

// Fenêtre modale d'aperçu d'import, dessinée avec le thème courant (sombre ou
// clair) et la couleur d'accentuation, comme la fenêtre principale.
bool ShowImportDialog(HWND owner, ImportDialogContext& ctx) {
    HINSTANCE inst = reinterpret_cast<HINSTANCE>(
        GetWindowLongPtrW(owner, GWLP_HINSTANCE));
    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = ImportWndProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kImportWindowClass;
        wc.hIcon = reinterpret_cast<HICON>(
            LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, Px(32), Px(32),
                       LR_DEFAULTCOLOR));
        wc.hIconSm = reinterpret_cast<HICON>(
            LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, Px(16), Px(16),
                       LR_DEFAULTCOLOR));
        if (!RegisterClassExW(&wc) &&
            GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            return false;
        }
        classRegistered = true;
    }
    const int clientW = Px(520);
    const int clientH = ImportDialogClientHeight(ctx);
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    const DWORD exStyle = WS_EX_DLGMODALFRAME;
    int x = 0, y = 0, outerW = 0, outerH = 0;
    ComputePopupPlacement(owner, clientW, clientH, style, exStyle, x, y,
                          outerW, outerH);
    HWND popup = CreateWindowExW(
        exStyle, kImportWindowClass,
        T(L"KeyBacklight Sync — Importer les paramètres",
          L"KeyBacklight Sync — Import settings"),
        style, x, y, outerW, outerH, owner, nullptr, inst, &ctx);
    if (!popup) {
        return false;
    }
    RunModalPopup(popup, owner);
    return ctx.accepted;
}

void OnImportClicked() {
    wchar_t path[MAX_PATH] = L"";
    OPENFILENAMEW ofn{};
    InitSettingsFileDialog(
        ofn, path, T(L"Importer les paramètres", L"Import settings"),
        T(L"Paramètres KeyBacklight Sync (*.ini)\0*.ini\0Tous les fichiers (*.*)\0*.*\0",
          L"KeyBacklight Sync settings (*.ini)\0*.ini\0All files (*.*)\0*.*\0"),
        OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER |
            OFN_NOCHANGEDIR);
    if (!GetOpenFileNameW(&ofn)) {
        return;
    }
    ImportPreview preview;
    std::wstring error;
    if (!ParseImportFile(path, preview, error)) {
        ShowThemedMessage(g.window, error, true);
        return;
    }
    ImportDialogContext ctx;
    ctx.preview = preview;
    ctx.path = path;
    for (int key = 0; key < kSetCount; ++key) {
        if (preview.present[key]) {
            ctx.rowKey[ctx.rowCount] = key;
            ctx.rowChecked[ctx.rowCount] = true;
            ++ctx.rowCount;
        }
    }
    ctx.allChecked = true;
    if (!ShowImportDialog(g.window, ctx)) {
        return;
    }
    bool selected[kSetCount] = {};
    int count = 0;
    for (int r = 0; r < ctx.rowCount; ++r) {
        if (ctx.rowChecked[r]) {
            selected[ctx.rowKey[r]] = true;
            ++count;
        }
    }
    if (count == 0) {
        return;
    }
    if (!ApplyImportSelection(preview, selected, error)) {
        ShowThemedMessage(g.window, error, true);
        return;
    }
    ReloadFromRegistry();
    wchar_t message[600];
    _snwprintf_s(message, _TRUNCATE,
                 T(L"%d paramètre(s) importé(s) depuis :\n%ls",
                   L"%d setting(s) imported from:\n%ls"),
                 count, path);
    ShowThemedMessage(g.window, message, false);
}

// ---------------------------------------------------------------------------
// Panneau « À propos »
// ---------------------------------------------------------------------------
constexpr wchar_t kAboutClass[] = L"KeyBacklightSyncAbout";

HWND g_aboutWindow = nullptr;
RECT g_aboutLink{};
RECT g_aboutRelease{};
RECT g_aboutClose{};
RECT g_aboutUpdate{};
std::wstring g_aboutUpdateStatus;
std::wstring g_aboutReleaseUrl;
bool g_aboutUpdateBusy = false;

enum AboutFocus {
    kAboutFocusRepo = 0,
    kAboutFocusRelease,
    kAboutFocusUpdate,
    kAboutFocusClose
};
int g_aboutFocus = kAboutFocusClose;

struct AboutUpdateResult {
    bool ok = false;
    std::wstring latest;
    UpdateError error = UpdateError::None;
    DWORD httpStatus = 0;
};

DWORD WINAPI AboutUpdateCheckThread(LPVOID param) {
    auto* result = new AboutUpdateResult();
    result->ok = CheckForUpdate(L"KeyBacklightSync", L"KeyBacklightSync",
                                result->latest, result->error,
                                result->httpStatus);
    if (!PostMessageW(static_cast<HWND>(param), kMsgAboutUpdateDone, 0,
                      reinterpret_cast<LPARAM>(result))) {
        delete result;
    }
    return 0;
}

int DrawAboutWrapped(HDC dc, const std::wstring& text, int x, int y,
                     int width, HFONT font, COLORREF color) {
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT r = {x, y, x + width, y};
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &r,
              DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
    const int h = r.bottom - r.top;
    r = {x, y, x + width, y + h};
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &r,
              DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, oldFont);
    return h;
}

void DrawAboutLink(HDC dc, const std::wstring& url, int x, int y, RECT& hit) {
    HGDIOBJ oldFont = SelectObject(dc, g.fontSmall);
    RECT measure = {0, 0, 0, 0};
    DrawTextW(dc, url.c_str(), static_cast<int>(url.size()), &measure,
              DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, oldFont);
    const int linkW = measure.right - measure.left;
    hit = {x, y - Px(2), x + linkW, y + Px(20)};
    RECT r = {x, y, x + linkW, y + Px(20)};
    DrawLabel(dc, url, r, g.fontSmall, g.theme.accent, DT_LEFT);
    HPEN pen = CreatePen(PS_SOLID, 1, g.theme.accent);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    MoveToEx(dc, x, y + Px(16), nullptr);
    LineTo(dc, x + linkW, y + Px(16));
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

void DrawAboutFocusRing(HDC dc, const RECT& rc) {
    Graphics graphics(dc);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
    GraphicsPath path;
    AddRoundRect(path, static_cast<REAL>(rc.left) + 0.5f,
                 static_cast<REAL>(rc.top) + 0.5f,
                 static_cast<REAL>(rc.right - rc.left - 1),
                 static_cast<REAL>(rc.bottom - rc.top - 1),
                 static_cast<REAL>(Px(4)));
    Pen ring(GdiColor(g.theme.accent), 1.5f);
    graphics.DrawPath(&ring, &path);
}

void DrawAboutButton(HDC dc, const RECT& rc, const wchar_t* text, bool accent,
                     bool focus, bool disabled) {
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
    COLORREF fillColor = accent ? g.theme.accent : g.theme.card;
    COLORREF textColor = accent ? g.theme.onAccent : g.theme.text;
    if (disabled) {
        fillColor = MixColor(fillColor, g.theme.card, 55);
        textColor = g.theme.muted;
    }
    {
        SolidBrush fill(GdiColor(fillColor));
        graphics.FillPath(&fill, &path);
    }
    if (!accent || disabled) {
        Pen border(GdiColor(g.theme.border), 1.0f);
        graphics.DrawPath(&border, &path);
    }
    if (focus) {
        Pen ring(GdiColor(accent ? g.theme.onAccent : g.theme.accent), 1.5f);
        graphics.DrawPath(&ring, &path);
    }
    HGDIOBJ old = SelectObject(dc, g.fontSegment);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, textColor);
    RECT tr = rc;
    DrawTextW(dc, text, -1, &tr,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
}

void PaintAbout(HWND hwnd) {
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
    {
        Graphics graphics(mem);
        graphics.SetSmoothingMode(SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
        SolidBrush background(GdiColor(g.theme.bg));
        graphics.FillRectangle(&background, 0, 0, width, height);
        DrawCard(graphics, client);
    }
    const int pad = Px(18);
    const int textLeft = pad;
    const int textWidth = width - 2 * pad;
    int y = pad;
    g_aboutLink = {};
    g_aboutRelease = {};

    HFONT titleFont = MakeFont(Px(22), 700, L"Segoe UI");
    RECT r = {textLeft, y, width - pad, y + Px(32)};
    DrawLabel(mem, L"KeyBacklight Sync", r, titleFont, g.theme.text,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DeleteObject(titleFont);
    y += Px(32);

    r = {textLeft, y, width - pad, y + Px(20)};
    DrawLabel(mem, std::wstring(L"Version ") + kAppVersion, r, g.fontSmall,
              g.theme.muted,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    y += Px(26);

    y += DrawAboutWrapped(
             mem,
             T(L"Rétroéclairage du clavier synchronisé sur la luminosité de "
               L"l'écran interne.",
               L"Keyboard backlight synchronized with the internal screen "
               L"brightness."),
             textLeft, y, textWidth, g.fontSmall, g.theme.text) +
         Px(12);

    r = {textLeft, y, width - pad, y + Px(20)};
    DrawLabel(mem, T(L"Licence : GPL-3.0-or-later",
                     L"License: GPL-3.0-or-later"),
              r, g.fontSmall, g.theme.text,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    y += Px(20);
    r = {textLeft, y, width - pad, y + Px(20)};
    DrawLabel(mem, L"Copyright (C) 2026 Jean-Cyril Poiraud <jclgms@gmail.com>",
              r, g.fontSmall, g.theme.text,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    y += Px(24);

    DrawAboutLink(mem, kRepoUrl, textLeft, y, g_aboutLink);
    if (g_aboutFocus == kAboutFocusRepo) {
        DrawAboutFocusRing(mem, g_aboutLink);
    }
    y += Px(28);

    y += DrawAboutWrapped(
        mem,
        T(L"Remerciements : gonwan (ideapad-keyboard-backlight), pilote Linux "
          L"ideapad-laptop (Rong Zhang), Pillow.",
          L"Acknowledgements: gonwan (ideapad-keyboard-backlight), Linux "
          L"ideapad-laptop driver (Rong Zhang), Pillow."),
        textLeft, y, textWidth, g.fontLabel, g.theme.muted);

    if (!g_aboutUpdateStatus.empty()) {
        y += Px(14);
        y += DrawAboutWrapped(mem, g_aboutUpdateStatus, textLeft, y, textWidth,
                              g.fontSmall, g.theme.text);
        if (!g_aboutReleaseUrl.empty()) {
            y += Px(8);
            DrawAboutLink(mem, g_aboutReleaseUrl, textLeft, y, g_aboutRelease);
            if (g_aboutFocus == kAboutFocusRelease) {
                DrawAboutFocusRing(mem, g_aboutRelease);
            }
            y += Px(20);
        }
    }

    const int closeW = Px(92);
    const int closeH = Px(30);
    g_aboutUpdate = {pad, height - pad - closeH, pad + Px(210),
                     height - pad};
    DrawAboutButton(mem, g_aboutUpdate,
                    T(L"Vérifier les mises à jour", L"Check for updates"),
                    false, g_aboutFocus == kAboutFocusUpdate,
                    g_aboutUpdateBusy);
    g_aboutClose = {width - pad - closeW, height - pad - closeH, width - pad,
                    height - pad};
    DrawAboutButton(mem, g_aboutClose, T(L"Fermer", L"Close"), true,
                    g_aboutFocus == kAboutFocusClose, false);

    BitBlt(dc, 0, 0, width, height, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

bool AboutFocusable(int control) {
    if (control == kAboutFocusRelease) {
        return !g_aboutReleaseUrl.empty();
    }
    if (control == kAboutFocusUpdate) {
        return !g_aboutUpdateBusy;
    }
    return true;
}

void SetAboutFocus(HWND hwnd, int control) {
    g_aboutFocus = control;
    InvalidateRect(hwnd, nullptr, FALSE);
}

void MoveAboutFocus(HWND hwnd, int direction) {
    const int order[] = {kAboutFocusRepo, kAboutFocusRelease, kAboutFocusUpdate,
                         kAboutFocusClose};
    const int count = static_cast<int>(sizeof(order) / sizeof(order[0]));
    int index = 0;
    for (int i = 0; i < count; ++i) {
        if (order[i] == g_aboutFocus) {
            index = i;
            break;
        }
    }
    for (int i = 0; i < count; ++i) {
        index = (index + direction + count) % count;
        if (AboutFocusable(order[index])) {
            SetAboutFocus(hwnd, order[index]);
            return;
        }
    }
}

void StartAboutUpdateCheck(HWND hwnd) {
    if (g_aboutUpdateBusy) {
        return;
    }
    g_aboutUpdateBusy = true;
    if (g_aboutFocus == kAboutFocusUpdate ||
        g_aboutFocus == kAboutFocusRelease) {
        g_aboutFocus = kAboutFocusClose;
    }
    g_aboutUpdateStatus =
        T(L"Vérification en cours…", L"Checking for updates…");
    g_aboutReleaseUrl.clear();
    InvalidateRect(hwnd, nullptr, FALSE);
    HANDLE thread = CreateThread(nullptr, 0, AboutUpdateCheckThread, hwnd, 0,
                                 nullptr);
    if (thread) {
        CloseHandle(thread);
    } else {
        g_aboutUpdateBusy = false;
        g_aboutUpdateStatus =
            T(L"Impossible de lancer la vérification.",
              L"Unable to start the update check.");
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

void ActivateAboutControl(HWND hwnd, int control) {
    switch (control) {
    case kAboutFocusClose:
        DestroyWindow(hwnd);
        break;
    case kAboutFocusRepo:
        ShellExecuteW(nullptr, L"open", kRepoUrl, nullptr, nullptr,
                      SW_SHOWNORMAL);
        break;
    case kAboutFocusRelease:
        if (!g_aboutReleaseUrl.empty()) {
            ShellExecuteW(nullptr, L"open", g_aboutReleaseUrl.c_str(), nullptr,
                          nullptr, SW_SHOWNORMAL);
        }
        break;
    case kAboutFocusUpdate:
        StartAboutUpdateCheck(hwnd);
        break;
    default:
        break;
    }
}

LRESULT CALLBACK AboutWndProc(HWND hwnd, UINT msg, WPARAM wParam,
                              LPARAM lParam) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        PaintAbout(hwnd);
        return 0;
    case WM_LBUTTONDOWN: {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (PtInRect(&g_aboutClose, pt)) {
            DestroyWindow(hwnd);
        } else if (PtInRect(&g_aboutLink, pt)) {
            g_aboutFocus = kAboutFocusRepo;
            InvalidateRect(hwnd, nullptr, FALSE);
            ActivateAboutControl(hwnd, kAboutFocusRepo);
        } else if (!g_aboutReleaseUrl.empty() &&
                   PtInRect(&g_aboutRelease, pt)) {
            g_aboutFocus = kAboutFocusRelease;
            InvalidateRect(hwnd, nullptr, FALSE);
            ActivateAboutControl(hwnd, kAboutFocusRelease);
        } else if (!g_aboutUpdateBusy && PtInRect(&g_aboutUpdate, pt)) {
            g_aboutFocus = kAboutFocusUpdate;
            ActivateAboutControl(hwnd, kAboutFocusUpdate);
        }
        return 0;
    }
    case kMsgAboutUpdateDone: {
        auto* result = reinterpret_cast<AboutUpdateResult*>(lParam);
        if (result) {
            if (!result->ok) {
                g_aboutUpdateStatus =
                    std::wstring(T(L"Impossible de vérifier les mises à jour : ",
                                   L"Cannot check for updates: ")) +
                    FormatUpdateError(result->error, result->httpStatus);
                g_aboutReleaseUrl.clear();
            } else if (IsNewerVersion(result->latest, kAppVersion)) {
                g_aboutUpdateStatus =
                    std::wstring(T(L"Nouvelle version disponible : ",
                                   L"Update available: ")) +
                    result->latest + T(L" (actuelle : ", L" (current: ") +
                    kAppVersion + L")";
                g_aboutReleaseUrl =
                    std::wstring(kRepoUrl) + L"/releases/tag/v" +
                    result->latest;
            } else {
                g_aboutUpdateStatus =
                    std::wstring(T(L"Vous utilisez déjà la dernière version (",
                                   L"You are already using the latest version (")) +
                    kAppVersion + L").";
                g_aboutReleaseUrl.clear();
            }
            delete result;
        }
        g_aboutUpdateBusy = false;
        if (g_aboutFocus == kAboutFocusRelease &&
            g_aboutReleaseUrl.empty()) {
            g_aboutFocus = kAboutFocusClose;
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            if (PtInRect(&g_aboutClose, pt) || PtInRect(&g_aboutLink, pt) ||
                (!g_aboutReleaseUrl.empty() && PtInRect(&g_aboutRelease, pt)) ||
                (!g_aboutUpdateBusy && PtInRect(&g_aboutUpdate, pt))) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
        }
        break;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            DestroyWindow(hwnd);
            return 0;
        }
        if (wParam == VK_TAB) {
            MoveAboutFocus(hwnd,
                           (GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1);
            return 0;
        }
        if (wParam == VK_RETURN || wParam == VK_SPACE) {
            ActivateAboutControl(hwnd, g_aboutFocus);
            return 0;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_aboutWindow = nullptr;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void ShowAbout() {
    if (g_aboutWindow) {
        SetForegroundWindow(g_aboutWindow);
        return;
    }
    ComputeTheme();
    HINSTANCE inst = reinterpret_cast<HINSTANCE>(
        GetWindowLongPtrW(g.window, GWLP_HINSTANCE));
    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = AboutWndProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = reinterpret_cast<HICON>(LoadImageW(
            inst, MAKEINTRESOURCEW(1), IMAGE_ICON, Px(32), Px(32),
            LR_DEFAULTCOLOR));
        wc.hIconSm = reinterpret_cast<HICON>(LoadImageW(
            inst, MAKEINTRESOURCEW(1), IMAGE_ICON, Px(16), Px(16),
            LR_DEFAULTCOLOR));
        wc.lpszClassName = kAboutClass;
        if (!RegisterClassExW(&wc) &&
            GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            return;
        }
        classRegistered = true;
    }
    RECT parent{};
    GetWindowRect(g.window, &parent);
    const int w = Px(480);
    const int h = Px(470);
    g_aboutUpdateStatus.clear();
    g_aboutReleaseUrl.clear();
    g_aboutLink = {};
    g_aboutRelease = {};
    g_aboutClose = {};
    g_aboutUpdate = {};
    g_aboutUpdateBusy = false;
    g_aboutFocus = kAboutFocusClose;
    int x = parent.left + ((parent.right - parent.left) - w) / 2;
    int y = parent.top + ((parent.bottom - parent.top) - h) / 2;
    RECT work{};
    if (MonitorWorkArea(MonitorFromWindow(g.window, MONITOR_DEFAULTTONEAREST),
                        work)) {
        if (x + w > work.right) {
            x = work.right - w;
        }
        if (y + h > work.bottom) {
            y = work.bottom - h;
        }
        if (x < work.left) {
            x = work.left;
        }
        if (y < work.top) {
            y = work.top;
        }
    }
    // Depuis le tray, les polices de l'interface n'existent pas : en créer
    // temporairement le temps du panneau modal.
    const bool tempFonts = !g.guiCreated;
    if (tempFonts) {
        CreateAppFonts();
    }
    EnableWindow(g.window, FALSE);
    g_aboutWindow = CreateWindowExW(
        WS_EX_DLGMODALFRAME, kAboutClass,
        T(L"À propos de KeyBacklight Sync", L"About KeyBacklight Sync"),
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, x, y, w, h, g.window,
        nullptr, inst, nullptr);
    if (!g_aboutWindow) {
        EnableWindow(g.window, TRUE);
        if (tempFonts && !g.guiCreated) {
            DeleteAppFonts();
        }
        return;
    }
    DWORD corner = 2;  // DWMWCP_ROUND
    SetDwmAttribute(g_aboutWindow, 33, &corner, sizeof(corner));
    ApplyDarkTitleBar(g_aboutWindow);
    SetForegroundWindow(g_aboutWindow);
    SetFocus(g_aboutWindow);
    MSG msg{};
    while (g_aboutWindow && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_aboutWindow) {
        DestroyWindow(g_aboutWindow);
    }
    if (tempFonts && !g.guiCreated) {
        DeleteAppFonts();
    }
    if (msg.message == WM_QUIT) {
        PostQuitMessage(static_cast<int>(msg.wParam));
    }
    EnableWindow(g.window, TRUE);
    SetForegroundWindow(g.window);
}

void OnCommand(int id, int code) {
    if (code != BN_CLICKED) {
        return;
    }
    if (id == kIdPageMain || id == kIdPageAdvanced) {
        const int page = id == kIdPageMain ? 0 : 1;
        if (g.currentPage != page) {
            g.currentPage = page;
            g.scrollY = 0;
            RECT client;
            GetClientRect(g.window, &client);
            UpdateScrollBar(g.window, client.bottom);
            Layout(client.right, client.bottom);
            g.hasLastState = false;
            Refresh();
        }
        return;
    }
    if (id == kIdSync) {
        ToggleSyncEnabled();
    } else if (id == kIdTimer) {
        ToggleTimerEnabled();
    } else if (id == kIdMouseActivity) {
        g.cfg.mouseActivity = !g.cfg.mouseActivity;
        const bool ok = PersistField(L"MouseActivity",
                                     g.cfg.mouseActivity ? 1 : 0);
        UpdateHooks();
        if (ok) {
            ApplyUserChange();
        }
    } else if (id == kIdAutostart) {
        const bool wanted = !g.cfg.autostartWanted;
        if (SetAutostart(wanted)) {
            g.cfg.autostartWanted = wanted;
            Refresh();
        } else {
            ShowError(T(L"Impossible de modifier la clé de démarrage automatique.",
                        L"Cannot modify the automatic startup key."));
        }
    } else if (id >= kIdThemeAuto && id <= kIdThemeDark) {
        const int mode = id - kIdThemeAuto;
        if (mode != g.themeMode &&
            PersistField(L"GuiTheme", static_cast<DWORD>(mode))) {
            g.themeMode = mode;
            RefreshTheme();
        }
    } else if (id == kIdBrightDec || id == kIdBrightInc) {
        if (g.engine.screenValid) {
            const int delta =
                id == kIdBrightInc ? kBrightnessStep : -kBrightnessStep;
            const int current = g.pendingBrightness >= 0
                                    ? g.pendingBrightness
                                    : g.engine.screenBrightness;
            SetScreenBrightness(ClampInt(current + delta, 0, 100));
        }
    } else if (id == kIdT1Dec || id == kIdT1Inc) {
        AdjustThreshLow(g.cfg, id == kIdT1Inc ? kThresholdStep
                                              : -kThresholdStep);
        if (PersistField(L"ThreshLow",
                         static_cast<DWORD>(g.cfg.threshLow))) {
            ApplyUserChange();
        }
    } else if (id == kIdT2Dec || id == kIdT2Inc) {
        AdjustThreshHigh(g.cfg, id == kIdT2Inc ? kThresholdStep
                                               : -kThresholdStep);
        if (PersistField(L"ThreshHigh",
                         static_cast<DWORD>(g.cfg.threshHigh))) {
            ApplyUserChange();
        }
    } else if (id == kIdDelayDec || id == kIdDelayInc) {
        AdjustTimerSeconds(g.cfg, id == kIdDelayInc ? kTimerStepSeconds
                                                    : -kTimerStepSeconds);
        if (PersistField(L"TimerSeconds",
                         static_cast<DWORD>(g.cfg.timerSeconds))) {
            ApplyUserChange();
        }
    } else if (id >= kIdManualBase && id < kIdManualBase + 3) {
        g.cfg.manualLevel = id - kIdManualBase;
        if (PersistField(L"ManualLevel",
                         static_cast<DWORD>(g.cfg.manualLevel))) {
            ApplyUserChange();
        }
    } else if (id >= kIdMapBase && id < kIdMapBase + 9) {
        const int index = id - kIdMapBase;
        const int row = index / 3;
        const int level = index % 3;
        const wchar_t* field = L"";
        if (row == 0) {
            g.cfg.levelLow = level;
            field = L"LevelLow";
        } else if (row == 1) {
            g.cfg.levelMid = level;
            field = L"LevelMid";
        } else {
            g.cfg.levelHigh = level;
            field = L"LevelHigh";
        }
        if (PersistField(field, static_cast<DWORD>(level))) {
            ApplyUserChange();
        }
    } else if (id >= kIdLangAuto && id <= kIdLangEn) {
        const int mode = id - kIdLangAuto;
        if (mode != g_langMode &&
            PersistField(L"Language", static_cast<DWORD>(mode))) {
            g_langMode = mode;
            g_english = ResolveEnglish(mode);
            Refresh();
        }
    } else if (id == kIdExport) {
        OnExportClicked();
    } else if (id == kIdImport) {
        OnImportClicked();
    } else if (id == kIdReset) {
        if (MessageBoxW(g.window,
                        T(L"Rétablir tous les paramètres par défaut ?",
                          L"Restore all settings to defaults?"),
                        L"KeyBacklight Sync",
                        MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2) == IDYES) {
            std::wstring error;
            if (!ResetAllSettings(error)) {
                ShowError(error.c_str());
            } else {
                ReloadFromRegistry();
            }
        }
    } else if (id == kIdAbout) {
        ShowAbout();
    }
    Refresh();
    ScheduleNextTimer();
}

// Recharge la configuration écrite dans HKCU (par la CLI ou un autre outil)
// et l'applique à chaud, sans redémarrer l'instance résidente.
void ReloadFromRegistry() {
    const Config old = g.cfg;
    const int oldTheme = g.themeMode;
    Config loaded;
    DiagError loadedError = DiagError::None;
    int loadedTheme = oldTheme;
    {
        ConfigLock lock;
        if (!lock.acquired()) {
            Refresh();
            return;
        }
        loaded = LoadConfig();
        loaded.autostartWanted = RunEntryExists();
        loadedError = LoadDiagError();
        LoadLanguageFromRegistry();
        loadedTheme =
            ClampInt(static_cast<int>(ReadDword(L"GuiTheme", oldTheme)), 0, 2);
    }
    g.cfg = loaded;
    g_lastError = loadedError;
    g.themeMode = loadedTheme;
    UpdateHooks();
    const bool kbdChanged =
        old.syncEnabled != g.cfg.syncEnabled ||
        old.levelLow != g.cfg.levelLow || old.levelMid != g.cfg.levelMid ||
        old.levelHigh != g.cfg.levelHigh || old.threshLow != g.cfg.threshLow ||
        old.threshHigh != g.cfg.threshHigh ||
        old.timerEnabled != g.cfg.timerEnabled ||
        old.timerSeconds != g.cfg.timerSeconds ||
        old.mouseActivity != g.cfg.mouseActivity ||
        old.manualLevel != g.cfg.manualLevel;
    if (!g.cfg.timerEnabled) {
        g.engine.idleOff = false;
    }
    if (kbdChanged) {
        ApplyUserChange();
    } else {
        ScheduleNextTimer();
    }
    if (g.themeMode != oldTheme) {
        RefreshTheme();
    }
    Refresh();
}

void OnTimer() {
    const ULONGLONG now = GetTickCount64();
    KillTimer(g.window, kTimerId);  // timer à échéance unique
    // Luminosité : événements WMI en temps normal, simple resynchronisation
    // toutes les 5 min ; repli en interrogation toutes les 1 s si l'abonnement
    // a échoué.
    const ULONGLONG pollInterval =
        g_wmi.eventHealthy() ? kScreenResyncMs : kScreenPollMs;
    if (now >= g.engine.lastScreenPollMs + pollInterval) {
        g.engine.lastScreenPollMs = now;
        int value = -1;
        if (g_wmi.Read(value)) {
            UpdateScreenBrightness(value);
        }
    }
    if (!g_wmi.eventHealthy() &&
        now >= g.lastWmiSubscribeRetryMs + kScreenSubscribeRetryMs) {
        g.lastWmiSubscribeRetryMs = now;
        // Recrée aussi la connexion WMI, pas seulement l'abonnement.
        g_wmi.Shutdown();
        if (g_wmi.Init()) {
            g_wmi.Subscribe(g.window);
        }
    }
    // En tray (interface non créée), le thème est recalculé à la réouverture
    // de la fenêtre (EnsureGuiCreated) au lieu d'être relu toutes les 60 s.
    // L'horodatage doit avancer dans tous les cas, sinon ScheduleNextTimer
    // reprogramme le timer à 20 ms dès que l'échéance est dépassée.
    if (now >= g.lastThemeCheckMs + kThemeCheckMs) {
        g.lastThemeCheckMs = now;
        if (g.guiCreated) {
            RefreshTheme();
        }
    }
    // Repli capot : abonnement absent/échoué ou état initial inconnu.
    if ((!g.lidNotify || !g.engine.lidKnown) &&
        now >= g.lastLidPollMs + kLidPollMs) {
        g.lastLidPollMs = now;
        bool lidKnown = false;
        const bool lidOpen = QueryLidState(lidKnown);
        if (lidKnown) {
            OnLidStateChanged(lidOpen);
        }
    }
    UpdateHooks();  // réessaie hook clavier / entrée brute souris si échec
    EngineTick(now);
    Refresh();
    ScheduleNextTimer();
}

// ---------------------------------------------------------------------------
// Fenêtre
// ---------------------------------------------------------------------------
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g.taskbarCreatedMsg != 0 && msg == g.taskbarCreatedMsg) {
        // Explorer a redémarré : réafficher l'icône de zone de notification.
        g.trayAdded = false;
        EnsureTrayIcon();
        UpdateTrayTip();
        return 0;
    }
    switch (msg) {
    case WM_GETMINMAXINFO: {
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        RECT r = {0, 0, Px(400), Px(240)};
        const DWORD style =
            static_cast<DWORD>(GetWindowLongW(hwnd, GWL_STYLE));
        const DWORD exStyle =
            static_cast<DWORD>(GetWindowLongW(hwnd, GWL_EXSTYLE));
        if (const auto adjust = GetAdjustForDpi()) {
            adjust(&r, style, FALSE, exStyle, static_cast<UINT>(g.dpi));
        } else {
            AdjustWindowRectEx(&r, style, FALSE, exStyle);
        }
        info->ptMinTrackSize.x = r.right - r.left;
        info->ptMinTrackSize.y = r.bottom - r.top;
        return 0;
    }
    case WM_CREATE: {
        g.window = hwnd;
        if (!g.themeReady) {
            ComputeTheme();
        }
        g.lidNotify = RegisterPowerSettingNotification(
            hwnd, &GUID_LIDSWITCH_STATE_CHANGE, DEVICE_NOTIFY_WINDOW_HANDLE);
        UpdateHooks();
        g_wmi.Subscribe(hwnd);
        const ULONGLONG now = GetTickCount64();
        g.engine.lastScreenPollMs = now;
        g.lastThemeCheckMs = now;
        g.lastWmiSubscribeRetryMs = now;
        g.engine.lastActivityMs = now;
        g.engine.idleSinceMs = 0;
        g.engine.idleOff = false;
        EngineTick(now);
        EnsureTrayIcon();
        if (!g.startHidden) {
            EnsureGuiCreated();
        }
        ScheduleNextTimer();
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        PaintWindow(hwnd);
        return 0;
    case WM_SHOWWINDOW:
        if (wParam && g.guiCreated) {
            g.hasLastState = false;
            Refresh(true);
        }
        return 0;
    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) {
            RECT client;
            GetClientRect(hwnd, &client);
            UpdateScrollBar(hwnd, client.bottom);
            Layout(client.right, client.bottom);
        }
        return 0;
    case WM_VSCROLL: {
        SCROLLINFO si{};
        si.cbSize = sizeof(si);
        si.fMask = SIF_ALL;
        GetScrollInfo(hwnd, SB_VERT, &si);
        int pos = g.scrollY;
        switch (LOWORD(wParam)) {
        case SB_LINEUP:
            pos -= Px(30);
            break;
        case SB_LINEDOWN:
            pos += Px(30);
            break;
        case SB_PAGEUP:
            pos -= Px(200);
            break;
        case SB_PAGEDOWN:
            pos += Px(200);
            break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION:
            pos = si.nTrackPos;
            break;
        case SB_TOP:
            pos = 0;
            break;
        case SB_BOTTOM:
            pos = LayoutContentHeight();
            break;
        default:
            break;
        }
        ScrollTo(hwnd, pos);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        ScrollTo(hwnd, g.scrollY - MulDiv(delta, Px(60), WHEEL_DELTA));
        return 0;
    }
    case WM_DPICHANGED: {
        const int newDpi = HIWORD(wParam);
        if (newDpi > 0 && newDpi != g.dpi) {
            g.dpi = newDpi;
            if (g.guiCreated) {
                RecreateAppFonts();
            }
        }
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left,
                     suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        if (g.guiCreated) {
            RECT client;
            GetClientRect(hwnd, &client);
            UpdateScrollBar(hwnd, client.bottom);
            Layout(client.right, client.bottom);
        }
        return 0;
    }
    case WM_DRAWITEM: {
        auto* item = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        const bool focus = (item->itemState & ODS_FOCUS) != 0;
        const int id = static_cast<int>(item->CtlID);
        if (id == kIdPageMain || id == kIdPageAdvanced) {
            const bool main = id == kIdPageMain;
            DrawSegment(
                item->hDC, item->rcItem,
                main ? T(L"Réglages principaux", L"Main settings")
                     : T(L"Réglages secondaires", L"Other settings"),
                main ? g.currentPage == 0 : g.currentPage == 1, focus,
                g.fontSegment);
            return TRUE;
        }
        if (id == kIdSync) {
            DrawSwitch(item->hDC, item->rcItem, g.cfg.syncEnabled, focus);
            return TRUE;
        }
        if (id == kIdTimer) {
            DrawSwitch(item->hDC, item->rcItem, g.cfg.timerEnabled, focus);
            return TRUE;
        }
        if (id == kIdMouseActivity) {
            DrawSwitch(item->hDC, item->rcItem, g.cfg.mouseActivity, focus);
            return TRUE;
        }
        if (id == kIdAutostart) {
            DrawSwitch(item->hDC, item->rcItem, g.cfg.autostartWanted, focus);
            return TRUE;
        }
        if (id >= kIdThemeAuto && id <= kIdThemeDark) {
            const int mode = id - kIdThemeAuto;
            const wchar_t* label =
                mode == 0   ? L"Auto"
                : mode == 1 ? T(L"Clair", L"Light")
                            : T(L"Sombre", L"Dark");
            DrawSegment(item->hDC, item->rcItem, label, g.themeMode == mode,
                         focus, g.fontSegment);
            return TRUE;
        }
        if (id == kIdBrightDec || id == kIdT1Dec || id == kIdT2Dec ||
            id == kIdDelayDec) {
            DrawStepButton(item->hDC, item->rcItem, L"−", focus);
            return TRUE;
        }
        if (id == kIdBrightInc || id == kIdT1Inc || id == kIdT2Inc ||
            id == kIdDelayInc) {
            DrawStepButton(item->hDC, item->rcItem, L"+", focus);
            return TRUE;
        }
        if (id >= kIdManualBase && id < kIdManualBase + 3) {
            const int level = id - kIdManualBase;
            DrawSegment(item->hDC, item->rcItem, kLevelSegmentNames[level],
                         g.cfg.manualLevel == level, focus, g.fontSegment);
            return TRUE;
        }
        if (id >= kIdMapBase && id < kIdMapBase + 9) {
            const int index = id - kIdMapBase;
            const int row = index / 3;
            const int level = index % 3;
            const int current = row == 0   ? g.cfg.levelLow
                                : row == 1 ? g.cfg.levelMid
                                           : g.cfg.levelHigh;
            DrawSegment(item->hDC, item->rcItem, kLevelSegmentNames[level],
                         current == level, focus, g.fontSegment);
            return TRUE;
        }
        if (id >= kIdLangAuto && id <= kIdLangEn) {
            const int mode = id - kIdLangAuto;
            const wchar_t* label = mode == 0   ? L"Auto"
                                   : mode == 1 ? L"FR"
                                               : L"EN";
            DrawSegment(item->hDC, item->rcItem, label, g_langMode == mode,
                         focus, g.fontSegment);
            return TRUE;
        }
        if (id == kIdExport || id == kIdImport || id == kIdReset ||
            id == kIdAbout) {
            const wchar_t* label =
                id == kIdExport   ? T(L"Exporter…", L"Export…")
                : id == kIdImport ? T(L"Importer…", L"Import…")
                : id == kIdReset  ? T(L"Réinitialiser…", L"Reset…")
                                  : T(L"À propos…", L"About…");
            DrawSegment(item->hDC, item->rcItem, label, false, focus,
                        g.fontSegment);
            return TRUE;
        }
        return FALSE;
    }
    case WM_COMMAND:
        OnCommand(LOWORD(wParam), HIWORD(wParam));
        return 0;
    case kTrayCallback: {
        const UINT event = static_cast<UINT>(lParam);
        if (event == WM_LBUTTONUP || event == WM_LBUTTONDBLCLK) {
            ShowMainWindow();
        } else if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU) {
            ShowTrayMenu();
        }
        return 0;
    }
    case kMsgShow:
        ShowMainWindow();
        return 0;
    case kMsgApplyBrightness:
        ApplyPendingBrightness();
        return 0;
    case kMsgBrightnessChanged: {
        int value = -1;
        if (g_wmi.TakeEventBrightness(value)) {
            UpdateScreenBrightness(value);
        }
        return 0;
    }
    case WM_INPUT:
        // Entrée brute souris (RIDEV_INPUTSINK) : simple horodatage d'activité.
        if (g.cfg.timerEnabled && g.cfg.mouseActivity) {
            g.engine.lastActivityMs = GetTickCount64();
            if (g.engine.idleOff) {
                PostMessageW(hwnd, kMsgActivity, 0, 0);
            }
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    case kMsgActivity:
        // Réveil après extinction par le minuteur (frappe ou souris).
        EngineTick(GetTickCount64());
        Refresh();
        ScheduleNextTimer();
        return 0;
    case kMsgReload:
        ReloadFromRegistry();
        return 0;
    case kMsgQuit:
        g.quitting = true;
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return 0;
    case WM_SETTINGCHANGE:
        if (lParam && wcscmp(reinterpret_cast<LPCWSTR>(lParam),
                              L"ImmersiveColorSet") == 0) {
            RefreshTheme();
        }
        return 0;
    case WM_POWERBROADCAST:
        if (wParam == PBT_POWERSETTINGCHANGE && lParam) {
            const auto* setting =
                reinterpret_cast<const POWERBROADCAST_SETTING*>(lParam);
            if (setting->DataLength >= sizeof(DWORD) &&
                IsEqualGUID(setting->PowerSetting,
                            GUID_LIDSWITCH_STATE_CHANGE)) {
                DWORD state = 0;
                memcpy(&state, setting->Data, sizeof(state));
                OnLidStateChanged(state != 0);
                return TRUE;
            }
            return TRUE;
        }
        if (wParam == PBT_APMRESUMEAUTOMATIC || wParam == PBT_APMRESUMESUSPEND) {
            g.engine.lastActivityMs = GetTickCount64();
            g.engine.idleOff = false;
            ApplyKbdLevel(true);
            Refresh();
            ScheduleNextTimer();
        }
        return TRUE;
    case WM_TIMER:
        if (wParam == kTimerId) {
            OnTimer();
        }
        return 0;
    case WM_CLOSE:
        if (!g.quitting) {
            // Fermer la fenêtre laisse l'application dans la zone de notification.
            ShowWindow(hwnd, SW_HIDE);
            // Libère contrôles, polices, brosse et pages résidentes en tray.
            DestroyGui();
            SetProcessWorkingSetSize(GetCurrentProcess(),
                                     static_cast<SIZE_T>(-1),
                                     static_cast<SIZE_T>(-1));
        } else {
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_DESTROY: {
        KillTimer(hwnd, kTimerId);
        g_wmi.Unsubscribe();
        if (g.lidNotify) {
            UnregisterPowerSettingNotification(g.lidNotify);
            g.lidNotify = nullptr;
        }
        if (g.keyboardHook) {
            UnhookWindowsHookEx(g.keyboardHook);
            g.keyboardHook = nullptr;
        }
        if (g.rawMouseRegistered) {
            RegisterMouseRawInput(false);
            g.rawMouseRegistered = false;
        }
        if (g.trayAdded) {
            NOTIFYICONDATAW nid{};
            nid.cbSize = sizeof(nid);
            nid.hWnd = hwnd;
            nid.uID = kTrayIconId;
            Shell_NotifyIconW(NIM_DELETE, &nid);
            g.trayAdded = false;
        }
        WINDOWPLACEMENT wp{};
        wp.length = sizeof(wp);
        if (GetWindowPlacement(hwnd, &wp)) {
            const RECT normal = wp.rcNormalPosition;
            WriteDword(L"GuiX", static_cast<DWORD>(normal.left));
            WriteDword(L"GuiY", static_cast<DWORD>(normal.top));
        }
        DeleteAppFonts();
        g.window = nullptr;
        PostQuitMessage(0);
        return 0;
    }
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

}  // namespace kbs
