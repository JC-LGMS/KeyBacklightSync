// SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "KeyBacklightSync.h"

namespace kbs {
bool SelfCheckResult = true;

void SelfCheck(bool condition, const wchar_t* label) {
    wprintf(L"[%ls] %ls\n", condition ? L"OK" : T(L"ECHEC", L"FAILED"),
            label);
    if (!condition) {
        SelfCheckResult = false;
    }
}

int RunSelfCheck() {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if ((!out || out == INVALID_HANDLE_VALUE) &&
        AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE* fp = nullptr;
        _wfreopen_s(&fp, L"CONOUT$", L"w", stdout);
    }

    Config defaults;
    NormalizeConfig(defaults);
    SelfCheck(defaults.threshLow == 25 && defaults.threshHigh == 60,
              T(L"seuils par défaut 25 / 60",
                L"default thresholds 25 / 60"));
    SelfCheck(defaults.mouseActivity && defaults.timerEnabled &&
                  defaults.timerSeconds == 30,
              T(L"minuteur 30 s et activité souris activés par défaut",
                L"30 s timer and mouse activity enabled by default"));
    SelfCheck(MapLevel(defaults, 0) == 0 && MapLevel(defaults, 25) == 0 &&
                  MapLevel(defaults, 26) == 1 && MapLevel(defaults, 60) == 1 &&
                  MapLevel(defaults, 61) == 2 && MapLevel(defaults, 100) == 2,
              T(L"mapping 0/25/26/60/61/100 -> 0/0/1/1/2/2",
                L"mapping 0/25/26/60/61/100 -> 0/0/1/1/2/2"));

    Config inverted;
    inverted.threshLow = 90;
    inverted.threshHigh = 20;
    NormalizeConfig(inverted);
    SelfCheck(inverted.threshHigh - inverted.threshLow >= kThresholdStep &&
                  inverted.threshLow >= 0 && inverted.threshHigh <= 100,
              T(L"seuils incohérents (90 / 20) corrigés",
                L"inconsistent thresholds (90 / 20) fixed"));

    Config edges;
    edges.threshLow = 100;
    edges.threshHigh = 0;
    NormalizeConfig(edges);
    SelfCheck(edges.threshLow == 95 && edges.threshHigh == 100,
              T(L"seuils bornés (100 / 0 -> 95 / 100)",
                L"bounded thresholds (100 / 0 -> 95 / 100)"));

    Config adj;
    AdjustThreshLow(adj, kThresholdStep);
    SelfCheck(adj.threshLow == 30,
              T(L"seuil bas +5 -> 30", L"low threshold +5 -> 30"));
    adj.threshHigh = 30;
    AdjustThreshLow(adj, kThresholdStep);
    SelfCheck(adj.threshLow == 25,
              T(L"seuil bas plafonné à haut - 5",
                L"low threshold capped at high - 5"));
    AdjustThreshHigh(adj, -kThresholdStep);
    SelfCheck(adj.threshHigh == 30,
              T(L"seuil haut plancher à bas + 5",
                L"high threshold floored at low + 5"));

    Config delay;
    AdjustTimerSeconds(delay, -1000);
    SelfCheck(delay.timerSeconds == kMinTimerSeconds,
              T(L"délai minimum 5 s", L"minimum delay 5 s"));
    AdjustTimerSeconds(delay, 1000);
    SelfCheck(delay.timerSeconds == kMaxTimerSeconds,
              T(L"délai maximum 600 s", L"maximum delay 600 s"));

    // Import : la paire de seuils est présentée et appliquée ensemble.
    {
        Config base;
        ImportPreview preview;
        std::wstring error;
        const bool parsed =
            ParseImportData("ThreshLow=90\n", base, 0, 0, preview, error);
        SelfCheck(parsed && preview.present[kSetThreshLow] &&
                      preview.present[kSetThreshHigh] &&
                      preview.newValue[kSetThreshLow] == 90 &&
                      preview.newValue[kSetThreshHigh] == 95,
                  T(L"import ThreshLow=90 : seuil haut normalisé à 95",
                    L"import ThreshLow=90: high threshold normalized to 95"));
        bool selected[kSetCount] = {};
        selected[kSetThreshLow] = true;
        Config applied = base;
        int theme = 0, lang = 0;
        ApplyImportToConfig(preview, selected, applied, theme, lang);
        SelfCheck(applied.threshLow == 90 && applied.threshHigh == 95,
                  T(L"import partiel d'un seuil applique la paire liée",
                    L"partial threshold import applies the linked pair"));
        selected[kSetThreshLow] = false;
        Config unchanged = base;
        ApplyImportToConfig(preview, selected, unchanged, theme, lang);
        SelfCheck(unchanged.threshLow == 25 && unchanged.threshHigh == 60,
                  T(L"aucun seuil sélectionné : seuils inchangés",
                    L"no threshold selected: thresholds unchanged"));
    }
    {
        Config base;
        ImportPreview preview;
        std::wstring error;
        const bool parsed =
            ParseImportData("ThreshHigh=15\n", base, 0, 0, preview, error);
        bool selected[kSetCount] = {};
        selected[kSetThreshHigh] = true;
        Config applied = base;
        int theme = 0, lang = 0;
        ApplyImportToConfig(preview, selected, applied, theme, lang);
        SelfCheck(parsed && applied.threshLow == 25 &&
                      applied.threshHigh == 30,
                  T(L"import ThreshHigh=15 seul : paire 25/30",
                    L"import ThreshHigh=15 only: pair 25/30"));
    }

    {
        Config base;
        ImportPreview preview;
        std::wstring error;
        SelfCheck(!ParseImportData("TimerSeconds=2\n", base, 0, 0, preview,
                                   error),
                  T(L"import : délai hors plage refusé",
                    L"import: out-of-range delay rejected"));
        SelfCheck(!ParseImportData("Inconnu=1\n", base, 0, 0, preview, error),
                  T(L"import : fichier sans clé reconnue refusé",
                    L"import: file with no recognized key rejected"));
        SelfCheck(ParseImportData("SyncEnabled=0\nTimerSeconds=60\n", base, 0,
                                  0, preview, error) &&
                      preview.present[kSetSyncEnabled] &&
                      preview.newValue[kSetSyncEnabled] == 0 &&
                      preview.newValue[kSetTimerSeconds] == 60,
                  T(L"import : valeurs valides reprises dans l'aperçu",
                    L"import: valid values included in preview"));
    }
    {
        const int testKeys[] = {kSetThreshLow, kSetThreshHigh};
        bool selected[kSetCount] = {};
        std::wstring error;
        SelfCheck(SelectImportKeys(L"ThreshLow", false, testKeys, 2, selected,
                                   error) &&
                      selected[kSetThreshLow] &&
                      !selected[kSetTimerSeconds],
                  T(L"sélection --only par clé",
                    L"--only selection by key"));
        SelfCheck(!SelectImportKeys(L"Bidule", false, testKeys, 2, selected,
                                    error),
                  T(L"sélection --only : clé inconnue refusée",
                    L"--only selection: unknown key rejected"));
        bool selectedNumbers[kSetCount] = {};
        SelfCheck(SelectImportKeys(L"1,2", true, testKeys, 2,
                                   selectedNumbers, error) &&
                      selectedNumbers[kSetThreshLow] &&
                      selectedNumbers[kSetThreshHigh],
                  T(L"sélection interactive par numéros",
                    L"interactive selection by number"));
    }

    SelfCheck(wcsstr(BuildAboutText().c_str(), kAppVersion) != nullptr,
              T(L"page À propos : version présente",
                L"About text: version present"));
    SelfCheck(IsNewerVersion(L"1.0.10", L"1.0.9") &&
                  IsNewerVersion(L"1.1.0", L"1.0.9") &&
                  !IsNewerVersion(L"1.0.9", L"1.0.9") &&
                  !IsNewerVersion(L"1.0.2", L"1.0.3") &&
                  IsNewerVersion(L"1.0.0", L"1.0.0-dev") &&
                  !IsNewerVersion(L"1.0.0-dev", L"1.0.0"),
              T(L"comparaison de versions sémantique",
                L"semantic version comparison"));
    {
        std::wstring tag;
        SelfCheck(ExtractReleaseTag("{\"tag_name\":\"v1.2.3\"}", tag) &&
                      tag == L"1.2.3",
                  T(L"extraction du tag de release",
                    L"release tag extraction"));
        SelfCheck(!ExtractReleaseTag("{\"body\":\"test\"}", tag),
                  T(L"réponse sans tag refusée",
                    L"response without tag rejected"));
        SelfCheck(!ExtractReleaseTag("{\"tag_name\":\"v1.2.x\"}", tag),
                  T(L"tag invalide refusé", L"invalid tag rejected"));
        SelfCheck(!ExtractReleaseTag("{\"tag_name\":\"v1..2\"}", tag),
                  T(L"tag à points vides refusé",
                    L"tag with empty version part rejected"));
    }
    SelfCheck(
        FormatUpdateError(UpdateError::Http, 503).find(L"503") !=
                std::wstring::npos &&
            FormatUpdateError(UpdateError::Network, 0) !=
                FormatUpdateError(UpdateError::InvalidResponse, 0),
        T(L"messages d'erreur de mise à jour", L"update error messages"));

    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int screen = -1;
    const bool wmiOk = g_wmi.Init() && g_wmi.Read(screen);
    if (wmiOk) {
        wprintf(T(L"Sonde écran (WMI, lecture seule) : %d %%\n",
                  L"Screen probe (WMI, read-only): %d %%\n"),
                screen);
    } else {
        wprintf(T(L"Sonde écran (WMI) : indisponible\n",
                  L"Screen probe (WMI): unavailable\n"));
    }
    uint32_t capability = 0;
    const bool kbdOk = ProbeKeyboard(capability);
    int level = -1;
    const bool levelOk = kbdOk && ReadKeyboardLevel(level);
    if (kbdOk) {
        wprintf(T(L"Sonde clavier (EnergyDrv, lecture seule) : capability=0x%X niveau=%d\n",
                  L"Keyboard probe (EnergyDrv, read-only): capability=0x%X level=%d\n"),
                capability, levelOk ? level : -1);
    } else {
        wprintf(T(L"Sonde clavier (EnergyDrv) : indisponible\n",
                  L"Keyboard probe (EnergyDrv): unavailable\n"));
    }
    g_wmi.Shutdown();
    if (SUCCEEDED(hr)) {
        CoUninitialize();
    }

    wprintf(T(L"Résultat : %ls\n", L"Result: %ls\n"),
            SelfCheckResult ? L"OK" : T(L"ECHEC", L"FAILED"));
    fflush(stdout);
    return SelfCheckResult ? 0 : 1;
}

bool HasArg(const wchar_t* name) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) {
        return false;
    }
    bool found = false;
    for (int i = 1; i < argc; ++i) {
        if (_wcsicmp(argv[i], name) == 0) {
            found = true;
            break;
        }
    }
    LocalFree(argv);
    return found;
}

}  // namespace kbs

using namespace kbs;

#ifndef KEYBACKLIGHTSYNC_CLI
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    LoadLanguageFromRegistry();
    if (HasArg(L"--selfcheck")) {
        return RunSelfCheck();
    }
    g.startHidden = HasArg(L"--tray");

    // Instance unique : une deuxième exécution ouvre la fenêtre existante
    // (avec une courte attente si la première instance crée encore sa fenêtre).
    HANDLE mutex = CreateMutexW(nullptr, TRUE, kMutexName);
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = nullptr;
        // La première instance peut sonder WMI (timeout 3 s) avant de créer
        // sa fenêtre : attendre jusqu'à 20 s.
        for (int attempt = 0; attempt < 400 && !existing; ++attempt) {
            existing = FindWindowW(kWindowClass, nullptr);
            if (!existing) {
                Sleep(50);
            }
        }
        if (existing) {
            PostMessageW(existing, kMsgShow, 0, 0);
        }
        CloseHandle(mutex);
        return 0;
    }

    // Conscience DPI par moniteur (v2) : l'interface s'adapte à chaque écran.
    if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
        SetProcessDPIAware();
    }

    // Position mémorisée en pixels physiques.
    DWORD rawX = 0, rawY = 0, type = 0;
    DWORD cb = sizeof(DWORD);
    bool hasPos = RegGetValueW(HKEY_CURRENT_USER, kRegSubKey, L"GuiX",
                               RRF_RT_REG_DWORD, &type, &rawX, &cb) ==
                  ERROR_SUCCESS;
    cb = sizeof(DWORD);
    if (hasPos) {
        hasPos = RegGetValueW(HKEY_CURRENT_USER, kRegSubKey, L"GuiY",
                              RRF_RT_REG_DWORD, &type, &rawY, &cb) ==
                 ERROR_SUCCESS;
    }
    HMONITOR targetMonitor = nullptr;
    if (hasPos) {
        const POINT pt = {static_cast<LONG>(rawX), static_cast<LONG>(rawY)};
        targetMonitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    } else {
        const POINT origin = {0, 0};
        targetMonitor = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    }
    g.dpi = MonitorDpi(targetMonitor);
    RECT work{};
    if (!MonitorWorkArea(targetMonitor, work)) {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    }

    {
        ConfigLock lock;
        g.cfg = LoadConfig();
        g.cfg.autostartWanted = RunEntryExists();
        g_lastError = LoadDiagError();
        g.themeMode =
            ClampInt(static_cast<int>(ReadDword(L"GuiTheme", 0)), 0, 2);
    }

    ComputeTheme();
    GdiplusStartupInput gdiplusInput;
    ULONG_PTR gdiplusToken = 0;
    if (GdiplusStartup(&gdiplusToken, &gdiplusInput, nullptr) != Ok) {
        CloseHandle(mutex);
        return 1;
    }

    HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_wmi.Init();
    int initialBrightness = -1;
    if (g_wmi.Read(initialBrightness)) {
        g.engine.screenValid = true;
        g.engine.screenBrightness = initialBrightness;
    }
    uint32_t capability = 0;
    g.engine.kbdAvailable = ProbeKeyboard(capability);
    bool lidKnown = false;
    g.engine.lidOpen = QueryLidState(lidKnown);
    g.engine.lidKnown = lidKnown;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kWindowClass;
    wc.hIcon = reinterpret_cast<HICON>(
        LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, Px(32), Px(32),
                   LR_DEFAULTCOLOR));
    wc.hIconSm = reinterpret_cast<HICON>(
        LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, Px(16), Px(16),
                   LR_DEFAULTCOLOR));
    if (!RegisterClassExW(&wc)) {
        g_wmi.Shutdown();
        if (SUCCEEDED(comHr)) {
            CoUninitialize();
        }
        GdiplusShutdown(gdiplusToken);
        CloseHandle(mutex);
        return 1;
    }
    g.taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
                        WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME |
                        WS_VSCROLL | WS_CLIPCHILDREN;
    const DWORD exStyle = 0;
    RECT wr = {0, 0, Px(kClientWidth), Px(kClientHeight)};
    const auto adjustForDpi = GetAdjustForDpi();
    auto adjustRect = [&](RECT& rect) {
        if (adjustForDpi) {
            adjustForDpi(&rect, style, FALSE, exStyle,
                         static_cast<UINT>(g.dpi));
        } else {
            AdjustWindowRectEx(&rect, style, FALSE, exStyle);
        }
    };
    adjustRect(wr);
    int outerW = wr.right - wr.left;
    int outerH = wr.bottom - wr.top;
    // Fenêtre adaptée à la zone de travail (défilement vertical si nécessaire).
    const int workH = work.bottom - work.top;
    if (outerH > workH) {
        const int nonClientH = outerH - Px(kClientHeight);
        RECT fitted = {0, 0, Px(kClientWidth), max(Px(240), workH - nonClientH)};
        adjustRect(fitted);
        outerW = fitted.right - fitted.left;
        outerH = fitted.bottom - fitted.top;
    }

    int windowX = CW_USEDEFAULT;
    int windowY = CW_USEDEFAULT;
    if (hasPos) {
        int x = static_cast<LONG>(rawX);
        int y = static_cast<LONG>(rawY);
        int maxX = work.right - outerW;
        int maxY = work.bottom - outerH;
        if (maxX < work.left) {
            maxX = work.left;
        }
        if (maxY < work.top) {
            maxY = work.top;
        }
        if (x < work.left) {
            x = work.left;
        } else if (x > maxX) {
            x = maxX;
        }
        if (y < work.top) {
            y = work.top;
        } else if (y > maxY) {
            y = maxY;
        }
        windowX = x;
        windowY = y;
    }

    wchar_t windowTitle[128];
    FormatWindowTitle(windowTitle, _countof(windowTitle));
    HWND hwnd = CreateWindowExW(
        exStyle, kWindowClass, windowTitle, style, windowX, windowY, outerW,
        outerH, nullptr, nullptr, instance, nullptr);
    if (!hwnd) {
        g_wmi.Shutdown();
        if (SUCCEEDED(comHr)) {
            CoUninitialize();
        }
        GdiplusShutdown(gdiplusToken);
        CloseHandle(mutex);
        return 1;
    }

    // Coins arrondis Windows 11 (attribut 33 = DWMWA_WINDOW_CORNER_PREFERENCE)
    // et barre de titre accordée au thème.
    DWORD corner = 2;  // DWMWCP_ROUND
    SetDwmAttribute(hwnd, 33, &corner, sizeof(corner));
    ApplyDarkTitleBar(hwnd);

    if (!g.startHidden) {
        ShowWindow(hwnd, showCommand ? showCommand : SW_SHOWNORMAL);
        UpdateWindow(hwnd);
    } else {
        // Consomme le premier ShowWindow avec l'état caché du STARTUPINFO
        // (sinon un ShowWindow ultérieur resterait masqué au premier appel).
        ShowWindow(hwnd, SW_HIDE);
        SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1),
                                 static_cast<SIZE_T>(-1));
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (g.trayIcon) {
        DestroyIcon(g.trayIcon);
        g.trayIcon = nullptr;
    }
    g_wmi.Shutdown();
    if (SUCCEEDED(comHr)) {
        CoUninitialize();
    }
    GdiplusShutdown(gdiplusToken);
    if (mutex) {
        CloseHandle(mutex);
    }
    return static_cast<int>(msg.wParam);
}
#else
int wmain(int argc, wchar_t** argv) {
    return kbs::CliMain(argc, argv);
}
#endif
