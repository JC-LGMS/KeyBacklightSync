// SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "KeyBacklightSync.h"

#ifdef KEYBACKLIGHTSYNC_CLI
namespace kbs {
// Interface en ligne de commande (KeyBacklightSyncCli.exe)
// ---------------------------------------------------------------------------
void CliWriteStream(DWORD stdId, const wchar_t* text) {
    HANDLE handle = GetStdHandle(stdId);
    if (!handle || handle == INVALID_HANDLE_VALUE) {
        return;
    }
    DWORD mode = 0;
    if (GetConsoleMode(handle, &mode)) {
        DWORD written = 0;
        WriteConsoleW(handle, text, static_cast<DWORD>(wcslen(text)), &written,
                      nullptr);
        return;
    }
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0,
                                          nullptr, nullptr);
    if (bytes <= 1) {
        return;
    }
    std::string utf8(static_cast<size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, &utf8[0], bytes, nullptr,
                        nullptr);
    DWORD written = 0;
    WriteFile(handle, utf8.data(), static_cast<DWORD>(bytes - 1), &written,
              nullptr);
}

void CliPrintV(DWORD stdId, const wchar_t* format, va_list args) {
    va_list copy;
    va_copy(copy, args);
    const int needed = _vscwprintf(format, copy);
    va_end(copy);
    if (needed <= 0) {
        return;
    }
    std::wstring text(static_cast<size_t>(needed) + 1, L'\0');
    _vsnwprintf_s(text.data(), text.size(), _TRUNCATE, format, args);
    text.resize(static_cast<size_t>(needed));
    CliWriteStream(stdId, text.c_str());
}

void CliPrint(const wchar_t* format, ...) {
    va_list args;
    va_start(args, format);
    CliPrintV(STD_OUTPUT_HANDLE, format, args);
    va_end(args);
}

void CliError(const wchar_t* format, ...) {
    va_list args;
    va_start(args, format);
    CliPrintV(STD_ERROR_HANDLE, format, args);
    va_end(args);
}

void CliPrintUsage(DWORD stdId) {
    if (g_english) {
        CliWriteStream(
            stdId,
            L"KeyBacklightSyncCli — command-line control for KeyBacklight Sync\n"
            L"\n"
            L"Commands:\n"
            L"  status                          Show state (app, screen, keyboard, settings)\n"
            L"  start                           Start the app in the notification area\n"
            L"  open                            Open the window (or start the app)\n"
            L"  quit                            Quit the resident app\n"
            L"  sync on|off                     Enable/disable screen → keyboard sync\n"
            L"  mouse on|off                    Count mouse activity in the timer\n"
            L"  timer on|off                    Enable/disable the back-off timer\n"
            L"  delay <seconds>                 Inactivity delay (5 to 600, step 5)\n"
            L"  threshold low|high <percent>    Screen brightness threshold (0 to 100, step 5)\n"
            L"  map low|mid|high <0|1|2>        Keyboard level for a range (0 off, 1, 2)\n"
            L"  level <0|1|2>                   Manual keyboard level (disables sync)\n"
            L"  brightness [<0..100>|+N|-N]     Read or set internal screen brightness\n"
            L"  theme auto|light|dark           Interface theme\n"
            L"  language auto|fr|en             Interface and CLI language\n"
            L"  autostart on|off                Start the app with Windows\n"
            L"  version                         Show version\n"
            L"  about                           Show application information\n"
            L"  reset [--yes|-y]                Restore all settings to defaults\n"
            L"  update-check                    Check for a newer published version\n"
            L"  export <file.ini>               Export settings to a file\n"
            L"  import <file.ini> [options]     Preview, choose, then import settings\n"
            L"      --dry-run | --preview       Show the preview only (no write)\n"
            L"      --only Key1,Key2            Consider only these keys from the file\n"
            L"      --all                       Select all settings (then confirm)\n"
            L"      --yes | -y                  Import without asking for confirmation\n"
            L"  selfcheck                       Self-check (logic + read-only hardware probe)\n"
            L"  help                            Show this help\n");
        return;
    }
    CliWriteStream(
        stdId,
        L"KeyBacklightSyncCli — contrôle en ligne de commande de KeyBacklight Sync\n"
        L"\n"
        L"Commandes :\n"
        L"  status                          Affiche l'état (application, écran, clavier, réglages)\n"
        L"  start                           Démarre l'application en zone de notification\n"
        L"  open                            Ouvre la fenêtre (ou démarre l'application)\n"
        L"  quit                            Quitte l'application résidente\n"
        L"  sync on|off                     Active/désactive le suivi écran → clavier\n"
        L"  mouse on|off                    Prise en compte de la souris par le minuteur\n"
        L"  timer on|off                    Active/désactive le minuteur d'extinction\n"
        L"  delay <secondes>                Délai d'inactivité (5 à 600, pas de 5)\n"
        L"  threshold low|high <pourcent>   Seuil de luminosité écran (0 à 100, pas de 5)\n"
        L"  map low|mid|high <0|1|2>        Niveau clavier d'une plage (0 éteint, 1, 2)\n"
        L"  level <0|1|2>                   Niveau manuel du clavier (désactive le suivi)\n"
        L"  brightness [<0..100>|+N|-N]     Lit ou règle la luminosité de l'écran interne\n"
        L"  theme auto|light|dark           Thème de l'interface\n"
        L"  language auto|fr|en             Langue de l'interface et de la CLI\n"
        L"  autostart on|off                Démarrage de l'application avec Windows\n"
        L"  version                         Affiche le numéro de version\n"
        L"  about                           Affiche les informations sur l'application\n"
        L"  reset [--yes|-y]                Rétablit tous les paramètres par défaut\n"
        L"  update-check                    Vérifie si une nouvelle version est publiée\n"
        L"  export <fichier.ini>            Exporte les paramètres vers un fichier\n"
        L"  import <fichier.ini> [options]  Affiche l'aperçu, fait choisir puis importe\n"
        L"      --dry-run | --preview       Affiche l'aperçu seulement (aucune écriture)\n"
        L"      --only Cle1,Cle2            Ne considère que ces clés du fichier\n"
        L"      --all                       Sélectionne tous les paramètres (puis confirmation)\n"
        L"      --yes | -y                  Importe sans demander de confirmation\n"
        L"  selfcheck                       Auto-contrôle (logique + sonde matérielle)\n"
        L"  help                            Affiche cette aide\n");
}

bool CliParseOnOff(const wchar_t* text, bool& value) {
    if (_wcsicmp(text, L"on") == 0 || wcscmp(text, L"1") == 0) {
        value = true;
        return true;
    }
    if (_wcsicmp(text, L"off") == 0 || wcscmp(text, L"0") == 0) {
        value = false;
        return true;
    }
    return false;
}

bool CliReadLine(std::wstring& line) {
    line.clear();
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    if (!in || in == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD mode = 0;
    if (GetConsoleMode(in, &mode)) {
        wchar_t buffer[512];
        DWORD read = 0;
        if (!ReadConsoleW(in, buffer, 510, &read, nullptr)) {
            return false;
        }
        line.assign(buffer, read);
        while (!line.empty() &&
               (line.back() == L'\r' || line.back() == L'\n')) {
            line.pop_back();
        }
        return true;
    }
    std::string bytes;
    char c = 0;
    DWORD got = 0;
    bool any = false;
    while (ReadFile(in, &c, 1, &got, nullptr) && got == 1) {
        any = true;
        if (c == '\n') {
            break;
        }
        if (c != '\r') {
            bytes.push_back(c);
        }
    }
    if (!any) {
        return false;
    }
    line = WidenUtf8(bytes);
    return true;
}

struct CliEnv {
    ScreenBrightness wmi;
    bool comOk = false;
    CliEnv() {
        comOk = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
        if (comOk) {
            wmi.Init();
        }
    }
    ~CliEnv() {
        wmi.Shutdown();
        if (comOk) {
            CoUninitialize();
        }
    }
};

HWND CliFindWindow() {
    return FindWindowW(kWindowClass, nullptr);
}

void CliNotifyReload(HWND hwnd) {
    if (!hwnd) {
        return;
    }
    DWORD_PTR result = 0;
    if (!SendMessageTimeoutW(hwnd, kMsgReload, 0, 0, SMTO_ABORTIFHUNG, 3000,
                             &result)) {
        CliError(T(L"Avertissement : l'application résidente n'a pas répondu ; le réglage sera pris en compte à son redémarrage.\n",
                   L"Warning: the resident app did not respond; the setting will apply after it restarts.\n"));
    }
}

bool CliWriteField(const wchar_t* name, DWORD value) {
    ConfigLock lock;
    return lock.acquired() && WriteDword(name, value);
}

template <typename Mutate>
bool CliEditConfig(Mutate mutate, Config& saved) {
    ConfigLock lock;
    if (!lock.acquired()) {
        CliError(T(L"Impossible d'enregistrer la configuration.\n",
                   L"Cannot save configuration.\n"));
        return false;
    }
    Config cfg = LoadConfig();
    mutate(cfg);
    NormalizeConfig(cfg);
    if (!SaveConfig(cfg)) {
        CliError(T(L"Impossible d'enregistrer la configuration.\n",
                   L"Cannot save configuration.\n"));
        return false;
    }
    saved = cfg;
    return true;
}

// Écrit la configuration puis l'applique : rechargement à chaud de l'instance
// résidente, ou application directe du niveau clavier si elle n'est pas lancée.
void CliWriteConfigAndApply(const Config& cfg) {
    const HWND hwnd = CliFindWindow();
    if (hwnd) {
        CliNotifyReload(hwnd);
        return;
    }
    // Gestion inactive si l'écran interne (capot) est fermé ou inconnu.
    bool lidKnown = false;
    if (!QueryLidState(lidKnown) || !lidKnown) {
        return;
    }
    uint32_t capability = 0;
    if (!ProbeKeyboard(capability)) {
        return;
    }
    int level = cfg.manualLevel;
    if (cfg.syncEnabled) {
        CliEnv env;
        int screen = -1;
        if (env.wmi.Read(screen)) {
            level = MapLevel(cfg, screen);
        }
    }
    SetKeyboardLevel(level);
}

bool CliStartGui(bool hidden) {
    const std::wstring exe = ModulePath(L"KeyBacklightSync.exe");
    if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) {
        return false;
    }
    const HINSTANCE result = ShellExecuteW(
        nullptr, L"open", exe.c_str(), hidden ? L"--tray" : nullptr,
        ModuleDir().c_str(), hidden ? SW_HIDE : SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(result) > 32;
}

void CliPrintStatus(CliEnv& env) {
    CliPrint(T(L"Version : %ls\n", L"Version: %ls\n"), kAppVersion);
    const HWND hwnd = CliFindWindow();
    if (hwnd) {
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        CliPrint(T(L"Application résidente : en cours (pid %lu)\n",
                   L"Resident app: running (pid %lu)\n"),
                 static_cast<unsigned long>(pid));
    } else {
        CliPrint(T(L"Application résidente : arrêtée\n",
                   L"Resident app: stopped\n"));
    }
    int screen = -1;
    if (env.wmi.Read(screen)) {
        CliPrint(T(L"Écran interne : %d %%\n", L"Internal screen: %d %%\n"),
                 screen);
    } else {
        CliPrint(T(L"Écran interne : indisponible\n",
                   L"Internal screen: unavailable\n"));
    }
    bool lidKnown = false;
    const bool lidOpen = QueryLidState(lidKnown);
    if (lidKnown) {
        CliPrint(T(L"Capot (écran interne) : %ls\n",
                   L"Lid (internal screen): %ls\n"),
                 lidOpen ? T(L"ouvert", L"open")
                         : T(L"fermé — gestion du clavier suspendue",
                             L"closed — keyboard management suspended"));
    } else {
        CliPrint(T(L"Capot (écran interne) : état inconnu\n",
                   L"Lid (internal screen): unknown state\n"));
    }
    uint32_t capability = 0;
    int level = -1;
    const bool kbdOk = ProbeKeyboard(capability);
    const bool levelOk = kbdOk && ReadKeyboardLevel(level);
    if (kbdOk && levelOk) {
        CliPrint(T(L"Clavier interne : %ls (niveau matériel lu)\n",
                   L"Internal keyboard: %ls (hardware level read)\n"),
                 kLevelNames[level]);
    } else if (kbdOk) {
        CliPrint(T(L"Clavier interne : niveau inconnu (EnergyDrv OK)\n",
                   L"Internal keyboard: unknown level (EnergyDrv OK)\n"));
    } else {
        CliPrint(T(L"Clavier interne : indisponible (EnergyDrv)\n",
                   L"Internal keyboard: unavailable (EnergyDrv)\n"));
    }
    CliPrint(T(L"Diagnostic WMI : %ls\n", L"WMI diagnostics: %ls\n"),
             env.wmi.ready() ? T(L"disponible (lecture)",
                                 L"available (read)")
                             : T(L"indisponible", L"unavailable"));
    CliPrint(T(L"Diagnostic EnergyDrv : %ls\n",
               L"EnergyDrv diagnostics: %ls\n"),
             kbdOk ? L"OK" : T(L"indisponible", L"unavailable"));
    CliPrint(T(L"Dernière erreur : %ls\n", L"Last error: %ls\n"),
             DiagErrorLabel(LoadDiagError()));
    Config cfg;
    int themeMode = 0;
    {
        ConfigLock lock;
        if (!lock.acquired()) {
            CliError(T(L"Avertissement : configuration en cours de modification.\n",
                       L"Warning: configuration is being modified.\n"));
        }
        cfg = LoadConfig();
        themeMode =
            ClampInt(static_cast<int>(ReadDword(L"GuiTheme", 0)), 0, 2);
    }
    CliPrint(T(L"Suivi écran → clavier : %ls\n",
               L"Screen → keyboard sync: %ls\n"),
             cfg.syncEnabled ? T(L"activé", L"enabled")
                             : T(L"désactivé", L"disabled"));
    CliPrint(T(L"  Écran ≤ %d %% → %ls\n", L"  Screen ≤ %d %% → %ls\n"),
             cfg.threshLow, kLevelNames[cfg.levelLow]);
    CliPrint(T(L"  Écran ≤ %d %% → %ls\n", L"  Screen ≤ %d %% → %ls\n"),
             cfg.threshHigh, kLevelNames[cfg.levelMid]);
    CliPrint(T(L"  Écran > %d %% → %ls\n", L"  Screen > %d %% → %ls\n"),
             cfg.threshHigh, kLevelNames[cfg.levelHigh]);
    CliPrint(T(L"Minuteur d'extinction : %ls (%d s)\n",
               L"Back-off timer: %ls (%d s)\n"),
             cfg.timerEnabled ? T(L"activé", L"enabled")
                              : T(L"désactivé", L"disabled"),
             cfg.timerSeconds);
    CliPrint(T(L"Activité souris : %ls\n", L"Mouse activity: %ls\n"),
             cfg.mouseActivity ? T(L"activée", L"enabled")
                               : T(L"désactivée", L"disabled"));
    CliPrint(T(L"Clavier (mode manuel) : %ls\n",
               L"Keyboard (manual mode): %ls\n"),
             kLevelNames[cfg.manualLevel]);
    const wchar_t* themeName =
        themeMode == 1   ? T(L"clair", L"light")
        : themeMode == 2 ? T(L"sombre", L"dark")
                         : L"auto";
    CliPrint(T(L"Thème : %ls\n", L"Theme: %ls\n"), themeName);
    const wchar_t* langName =
        g_langMode == 0
            ? (g_english ? L"auto (English)" : L"auto (français)")
            : (g_langMode == 1 ? L"français" : L"English");
    CliPrint(T(L"Langue : %ls\n", L"Language: %ls\n"), langName);
    CliPrint(T(L"Démarrage avec Windows : %ls\n",
               L"Start with Windows: %ls\n"),
             RunEntryExists() ? T(L"activé", L"enabled")
                              : T(L"désactivé", L"disabled"));
}

int CliMain(int argc, wchar_t** argv) {
    LoadLanguageFromRegistry();
    if (argc < 2) {
        CliPrintUsage(STD_ERROR_HANDLE);
        return 1;
    }
    const std::wstring cmd = argv[1];
    if (_wcsicmp(cmd.c_str(), L"help") == 0 ||
        _wcsicmp(cmd.c_str(), L"--help") == 0 ||
        _wcsicmp(cmd.c_str(), L"-h") == 0 ||
        _wcsicmp(cmd.c_str(), L"/?") == 0) {
        CliPrintUsage(STD_OUTPUT_HANDLE);
        return 0;
    }
    if (_wcsicmp(cmd.c_str(), L"version") == 0 ||
        _wcsicmp(cmd.c_str(), L"--version") == 0 ||
        _wcsicmp(cmd.c_str(), L"-v") == 0) {
        CliPrint(L"KeyBacklight Sync %ls\n", kAppVersion);
        return 0;
    }
    if (_wcsicmp(argv[1], L"about") == 0) {
        CliPrint(L"%ls\n", BuildAboutText().c_str());
        return 0;
    }
    if (_wcsicmp(argv[1], L"selfcheck") == 0) {
        return RunSelfCheck();
    }
    if (_wcsicmp(argv[1], L"update-check") == 0) {
        std::wstring latest;
        UpdateError updateError = UpdateError::None;
        DWORD updateHttpStatus = 0;
        if (!CheckForUpdate(L"KeyBacklightSync", L"KeyBacklightSync", latest,
                            updateError, updateHttpStatus)) {
            CliError(T(L"Impossible de vérifier les mises à jour : %ls\n",
                       L"Cannot check for updates: %ls\n"),
                     FormatUpdateError(updateError, updateHttpStatus).c_str());
            return 1;
        }
        if (IsNewerVersion(latest, kAppVersion)) {
            CliPrint(T(L"Nouvelle version disponible : %ls (actuelle : %ls)\n"
                       L"Lien : https://github.com/JC-LGMS/KeyBacklightSync/releases/tag/v%ls\n",
                       L"Update available: %ls (current: %ls)\n"
                       L"Link: https://github.com/JC-LGMS/KeyBacklightSync/releases/tag/v%ls\n"),
                     latest.c_str(), kAppVersion, latest.c_str());
        } else {
            CliPrint(T(L"Dernière version : %ls (à jour)\n",
                       L"Latest version: %ls (up to date)\n"),
                     kAppVersion);
        }
        return 0;
    }
    if (_wcsicmp(argv[1], L"reset") == 0) {
        bool assumeYes = false;
        for (int i = 2; i < argc; ++i) {
            if (_wcsicmp(argv[i], L"--yes") == 0 ||
                _wcsicmp(argv[i], L"-y") == 0) {
                assumeYes = true;
            } else {
                CliError(T(L"Option inconnue : %ls\n",
                           L"Unknown option: %ls\n"),
                         argv[i]);
                return 1;
            }
        }
        if (!assumeYes) {
            CliPrint(T(L"Rétablir tous les paramètres par défaut ? [o/N] : ",
                       L"Restore all settings to defaults? [y/N]: "));
            std::wstring answer;
            if (!CliReadLine(answer)) {
                CliError(T(L"\nAucune entrée : réinitialisation annulée.\n",
                           L"\nNo input: reset cancelled.\n"));
                return 1;
            }
            answer = TrimText(answer);
            if (_wcsicmp(answer.c_str(), L"o") != 0 &&
                _wcsicmp(answer.c_str(), L"oui") != 0 &&
                _wcsicmp(answer.c_str(), L"y") != 0 &&
                _wcsicmp(answer.c_str(), L"yes") != 0) {
                CliPrint(T(L"\nRéinitialisation annulée.\n",
                           L"\nReset cancelled.\n"));
                return 0;
            }
        }
        std::wstring resetError;
        if (!ResetAllSettings(resetError)) {
            CliError(L"%ls\n", resetError.c_str());
            return 1;
        }
        LoadLanguageFromRegistry();
        Config resetCfg;
        {
            ConfigLock lock;
            resetCfg = LoadConfig();
        }
        CliWriteConfigAndApply(resetCfg);
        CliPrint(T(L"Paramètres réinitialisés aux valeurs par défaut.\n",
                   L"Settings reset to defaults.\n"));
        return 0;
    }
    auto needArgs = [&](int count) {
        if (argc < 2 + count) {
            CliError(T(L"Argument manquant. Voir « KeyBacklightSyncCli help ».\n",
                       L"Missing argument. See \"KeyBacklightSyncCli help\".\n"));
            return false;
        }
        return true;
    };

    if (_wcsicmp(argv[1], L"status") == 0) {
        CliEnv env;
        CliPrintStatus(env);
        return 0;
    }
    if (_wcsicmp(argv[1], L"start") == 0) {
        if (CliFindWindow()) {
            CliPrint(T(L"Application déjà démarrée.\n",
                       L"App already running.\n"));
            return 0;
        }
        if (!CliStartGui(true)) {
            CliError(T(L"Impossible de démarrer KeyBacklightSync.exe.\n",
                       L"Cannot start KeyBacklightSync.exe.\n"));
            return 1;
        }
        CliPrint(T(L"Application démarrée en zone de notification.\n",
                   L"App started in the notification area.\n"));
        return 0;
    }
    if (_wcsicmp(argv[1], L"open") == 0 ||
        _wcsicmp(argv[1], L"show") == 0) {
        const HWND hwnd = CliFindWindow();
        if (hwnd) {
            PostMessageW(hwnd, kMsgShow, 0, 0);
            CliPrint(T(L"Fenêtre ouverte.\n", L"Window opened.\n"));
            return 0;
        }
        if (!CliStartGui(false)) {
            CliError(T(L"Impossible de démarrer KeyBacklightSync.exe.\n",
                       L"Cannot start KeyBacklightSync.exe.\n"));
            return 1;
        }
        CliPrint(T(L"Application démarrée.\n", L"App started.\n"));
        return 0;
    }
    if (_wcsicmp(argv[1], L"quit") == 0) {
        const HWND hwnd = CliFindWindow();
        if (!hwnd) {
            CliPrint(T(L"L'application n'est pas démarrée.\n",
                       L"The app is not running.\n"));
            return 0;
        }
        PostMessageW(hwnd, kMsgQuit, 0, 0);
        CliPrint(T(L"Fermeture demandée.\n", L"Quit requested.\n"));
        return 0;
    }
    if (_wcsicmp(argv[1], L"language") == 0) {
        if (!needArgs(1)) {
            return 1;
        }
        int mode = -1;
        if (_wcsicmp(argv[2], L"auto") == 0) {
            mode = 0;
        } else if (_wcsicmp(argv[2], L"fr") == 0) {
            mode = 1;
        } else if (_wcsicmp(argv[2], L"en") == 0) {
            mode = 2;
        } else {
            CliError(T(L"Langue attendue : auto, fr ou en.\n",
                       L"Expected language: auto, fr or en.\n"));
            return 1;
        }
        if (!CliWriteField(L"Language", static_cast<DWORD>(mode))) {
            CliError(T(L"Impossible d'enregistrer la langue.\n",
                       L"Cannot save language.\n"));
            return 1;
        }
        LoadLanguageFromRegistry();
        CliNotifyReload(CliFindWindow());
        const wchar_t* langName =
            mode == 0 ? (g_english ? L"auto (English)" : L"auto (français)")
            : mode == 1 ? L"français"
                        : L"English";
        CliPrint(T(L"Langue : %ls\n", L"Language: %ls\n"), langName);
        return 0;
    }
    if (_wcsicmp(argv[1], L"sync") == 0 ||
        _wcsicmp(argv[1], L"mouse") == 0 ||
        _wcsicmp(argv[1], L"timer") == 0) {
        if (!needArgs(1)) {
            return 1;
        }
        bool on = false;
        if (!CliParseOnOff(argv[2], on)) {
            CliError(T(L"Valeur attendue : on ou off.\n",
                       L"Expected value: on or off.\n"));
            return 1;
        }
        Config cfg;
        if (!CliEditConfig(
                [&](Config& c) {
                    if (_wcsicmp(argv[1], L"sync") == 0) {
                        c.syncEnabled = on;
                    } else if (_wcsicmp(argv[1], L"mouse") == 0) {
                        c.mouseActivity = on;
                    } else {
                        c.timerEnabled = on;
                    }
                },
                cfg)) {
            return 1;
        }
        CliWriteConfigAndApply(cfg);
        if (_wcsicmp(argv[1], L"sync") == 0) {
            CliPrint(T(L"Suivi écran → clavier : %ls\n",
                       L"Screen → keyboard sync: %ls\n"),
                     on ? T(L"activé", L"enabled")
                        : T(L"désactivé", L"disabled"));
        } else if (_wcsicmp(argv[1], L"mouse") == 0) {
            CliPrint(T(L"Activité souris : %ls\n",
                       L"Mouse activity: %ls\n"),
                     on ? T(L"activée", L"enabled")
                        : T(L"désactivée", L"disabled"));
        } else {
            CliPrint(T(L"Minuteur d'extinction : %ls\n",
                       L"Back-off timer: %ls\n"),
                     on ? T(L"activé", L"enabled")
                        : T(L"désactivé", L"disabled"));
        }
        return 0;
    }
    if (_wcsicmp(argv[1], L"delay") == 0) {
        if (!needArgs(1)) {
            return 1;
        }
        int seconds = 0;
        if (!ParseIntText(argv[2], seconds) ||
            seconds < kMinTimerSeconds || seconds > kMaxTimerSeconds) {
            CliError(T(L"Délai invalide (attendu : %d à %d secondes).\n",
                       L"Invalid delay (expected: %d to %d seconds).\n"),
                     kMinTimerSeconds, kMaxTimerSeconds);
            return 1;
        }
        Config cfg;
        if (!CliEditConfig([&](Config& c) { c.timerSeconds = seconds; }, cfg)) {
            return 1;
        }
        CliWriteConfigAndApply(cfg);
        CliPrint(T(L"Délai d'inactivité : %d s\n",
                   L"Inactivity delay: %d s\n"),
                 cfg.timerSeconds);
        return 0;
    }
    if (_wcsicmp(argv[1], L"threshold") == 0) {
        if (!needArgs(2)) {
            return 1;
        }
        int percent = 0;
        if (!ParseIntText(argv[3], percent) || percent < 0 || percent > 100) {
            CliError(T(L"Seuil invalide (attendu : 0 à 100).\n",
                       L"Invalid threshold (expected: 0 to 100).\n"));
            return 1;
        }
        const bool low = _wcsicmp(argv[2], L"low") == 0;
        const bool high = _wcsicmp(argv[2], L"high") == 0;
        if (!low && !high) {
            CliError(T(L"Seuil attendu : low ou high.\n",
                       L"Expected threshold: low or high.\n"));
            return 1;
        }
        Config cfg;
        if (!CliEditConfig(
                [&](Config& c) {
                    if (low) {
                        c.threshLow = percent;
                    } else {
                        c.threshHigh = percent;
                    }
                },
                cfg)) {
            return 1;
        }
        CliWriteConfigAndApply(cfg);
        CliPrint(
            T(L"Seuils : écran ≤ %d %% → %ls ; ≤ %d %% → %ls ; > %d %% → %ls\n",
              L"Thresholds: screen ≤ %d %% → %ls; ≤ %d %% → %ls; > %d %% → %ls\n"),
            cfg.threshLow, kLevelNames[cfg.levelLow], cfg.threshHigh,
            kLevelNames[cfg.levelMid], cfg.threshHigh,
            kLevelNames[cfg.levelHigh]);
        return 0;
    }
    if (_wcsicmp(argv[1], L"map") == 0) {
        if (!needArgs(2)) {
            return 1;
        }
        int level = 0;
        if (!ParseIntText(argv[3], level) || level < 0 || level > 2) {
            CliError(T(L"Niveau invalide (attendu : 0, 1 ou 2).\n",
                       L"Invalid level (expected: 0, 1 or 2).\n"));
            return 1;
        }
        if (_wcsicmp(argv[2], L"low") != 0 &&
            _wcsicmp(argv[2], L"mid") != 0 &&
            _wcsicmp(argv[2], L"high") != 0) {
            CliError(T(L"Plage attendue : low, mid ou high.\n",
                       L"Expected range: low, mid or high.\n"));
            return 1;
        }
        const wchar_t* rangeName =
            _wcsicmp(argv[2], L"low") == 0   ? T(L"basse", L"low")
            : _wcsicmp(argv[2], L"mid") == 0 ? T(L"moyenne", L"middle")
                                             : T(L"haute", L"high");
        Config cfg;
        if (!CliEditConfig(
                [&](Config& c) {
                    if (_wcsicmp(argv[2], L"low") == 0) {
                        c.levelLow = level;
                    } else if (_wcsicmp(argv[2], L"mid") == 0) {
                        c.levelMid = level;
                    } else {
                        c.levelHigh = level;
                    }
                },
                cfg)) {
            return 1;
        }
        CliWriteConfigAndApply(cfg);
        CliPrint(T(L"Plage %ls : %ls\n", L"%ls range: %ls\n"), rangeName,
                 kLevelNames[level]);
        return 0;
    }
    if (_wcsicmp(argv[1], L"level") == 0) {
        if (!needArgs(1)) {
            return 1;
        }
        int level = 0;
        if (!ParseIntText(argv[2], level) || level < 0 || level > 2) {
            CliError(T(L"Niveau invalide (attendu : 0, 1 ou 2).\n",
                       L"Invalid level (expected: 0, 1 or 2).\n"));
            return 1;
        }
        Config cfg;
        if (!CliEditConfig(
                [&](Config& c) {
                    c.manualLevel = level;
                    c.syncEnabled = false;
                },
                cfg)) {
            return 1;
        }
        CliWriteConfigAndApply(cfg);
        CliPrint(T(L"Clavier : %ls (mode manuel, suivi écran désactivé)\n",
                   L"Keyboard: %ls (manual mode, screen sync disabled)\n"),
                 kLevelNames[level]);
        return 0;
    }
    if (_wcsicmp(argv[1], L"brightness") == 0) {
        CliEnv env;
        int current = -1;
        if (!env.wmi.Read(current)) {
            CliError(T(L"Luminosité de l'écran interne indisponible (WMI).\n",
                       L"Internal screen brightness unavailable (WMI).\n"));
            return 1;
        }
        if (argc < 3) {
            CliPrint(T(L"Luminosité de l'écran : %d %%\n",
                       L"Screen brightness: %d %%\n"),
                     current);
            return 0;
        }
        int value = 0;
        if (!ParseIntText(argv[2], value)) {
            CliError(T(L"Valeur attendue : nombre entre 0 et 100, +N ou -N.\n",
                       L"Expected value: number between 0 and 100, +N or -N.\n"));
            return 1;
        }
        int target = value;
        const wchar_t first = argv[2][0];
        if (first == L'+' || first == L'-') {
            target = current + value;
        }
        if (target < 0 || target > 100) {
            CliError(T(L"Valeur hors plage (0 à 100).\n",
                       L"Value out of range (0 to 100).\n"));
            return 1;
        }
        if (!env.wmi.Write(target)) {
            CliError(T(L"Impossible de régler la luminosité de l'écran.\n",
                       L"Cannot set screen brightness.\n"));
            return 1;
        }
        int readBack = -1;
        if (env.wmi.Read(readBack)) {
            target = readBack;
        }
        CliPrint(T(L"Luminosité de l'écran : %d %%\n",
                   L"Screen brightness: %d %%\n"),
                 target);
        if (!CliFindWindow()) {
            bool lidKnown = false;
            const bool lidOpen = QueryLidState(lidKnown);
            if (lidOpen && lidKnown) {
                Config cfg;
                {
                    ConfigLock lock;
                    cfg = LoadConfig();
                }
                uint32_t capability = 0;
                if (ProbeKeyboard(capability)) {
                    const int level = cfg.syncEnabled
                                          ? MapLevel(cfg, target)
                                          : cfg.manualLevel;
                    SetKeyboardLevel(level);
                }
            }
        }
        return 0;
    }
    if (_wcsicmp(argv[1], L"theme") == 0) {
        if (!needArgs(1)) {
            return 1;
        }
        int mode = -1;
        if (_wcsicmp(argv[2], L"auto") == 0) {
            mode = 0;
        } else if (_wcsicmp(argv[2], L"light") == 0) {
            mode = 1;
        } else if (_wcsicmp(argv[2], L"dark") == 0) {
            mode = 2;
        } else {
            CliError(T(L"Thème attendu : auto, light ou dark.\n",
                       L"Expected theme: auto, light or dark.\n"));
            return 1;
        }
        if (!CliWriteField(L"GuiTheme", static_cast<DWORD>(mode))) {
            CliError(T(L"Impossible d'enregistrer le thème.\n",
                       L"Cannot save theme.\n"));
            return 1;
        }
        CliNotifyReload(CliFindWindow());
        CliPrint(T(L"Thème : %ls\n", L"Theme: %ls\n"),
                 mode == 0   ? L"auto"
                 : mode == 1 ? T(L"clair", L"light")
                             : T(L"sombre", L"dark"));
        return 0;
    }
    if (_wcsicmp(argv[1], L"autostart") == 0) {
        if (!needArgs(1)) {
            return 1;
        }
        bool on = false;
        if (!CliParseOnOff(argv[2], on)) {
            CliError(T(L"Valeur attendue : on ou off.\n",
                       L"Expected value: on or off.\n"));
            return 1;
        }
        if (!SetAutostart(on)) {
            CliError(T(L"Impossible de modifier la clé de démarrage automatique.\n",
                       L"Cannot modify the automatic startup key.\n"));
            return 1;
        }
        CliNotifyReload(CliFindWindow());
        CliPrint(T(L"Démarrage avec Windows : %ls\n",
                   L"Start with Windows: %ls\n"),
                 on ? T(L"activé", L"enabled")
                    : T(L"désactivé", L"disabled"));
        return 0;
    }

    if (_wcsicmp(argv[1], L"export") == 0) {
        if (!needArgs(1)) {
            return 1;
        }
        std::wstring error;
        if (!ExportSettingsFile(argv[2], error)) {
            CliError(L"%ls\n", error.c_str());
            return 1;
        }
        CliPrint(T(L"Paramètres exportés vers : %ls\n",
                   L"Settings exported to: %ls\n"),
                 argv[2]);
        return 0;
    }
    if (_wcsicmp(argv[1], L"import") == 0) {
        if (!needArgs(1)) {
            return 1;
        }
        const wchar_t* path = argv[2];
        bool dryRun = false;
        bool selectAll = false;
        bool assumeYes = false;
        bool onlySpecified = false;
        std::wstring onlyList;
        for (int i = 3; i < argc; ++i) {
            const wchar_t* arg = argv[i];
            if (_wcsicmp(arg, L"--dry-run") == 0 ||
                _wcsicmp(arg, L"--preview") == 0) {
                dryRun = true;
            } else if (_wcsicmp(arg, L"--all") == 0) {
                selectAll = true;
            } else if (_wcsicmp(arg, L"--yes") == 0 ||
                       _wcsicmp(arg, L"-y") == 0) {
                assumeYes = true;
            } else if (_wcsicmp(arg, L"--only") == 0) {
                bool got = false;
                while (i + 1 < argc && argv[i + 1][0] != L'-') {
                    if (got) {
                        onlyList += L',';
                    }
                    onlyList += argv[++i];
                    got = true;
                }
                if (!got) {
                    CliError(T(L"Argument manquant pour --only.\n",
                               L"Missing argument for --only.\n"));
                    return 1;
                }
                onlySpecified = true;
            } else {
                CliError(T(L"Option inconnue : %ls\n",
                           L"Unknown option: %ls\n"),
                         arg);
                return 1;
            }
        }
        ImportPreview preview;
        std::wstring error;
        if (!ParseImportFile(path, preview, error)) {
            CliError(L"%ls\n", error.c_str());
            return 1;
        }
        int keys[kSetCount];
        int presentCount = 0;
        CliPrint(T(L"Paramètres à importer depuis %ls :\n",
                   L"Settings to import from %ls:\n"),
                 path);
        for (int key = 0; key < kSetCount; ++key) {
            if (!preview.present[key]) {
                continue;
            }
            keys[presentCount++] = key;
            const std::wstring before =
                FormatSettingValue(key, preview.currentValue[key]);
            const std::wstring after =
                FormatSettingValue(key, preview.newValue[key]);
            CliPrint(L"  [%d] %ls (%ls) : %ls → %ls\n", presentCount,
                     kSettingLabels[key], kSettingKeyNames[key],
                     before.c_str(), after.c_str());
        }
        if (dryRun && !onlySpecified && !selectAll && !assumeYes) {
            CliPrint(T(L"Aperçu seulement : aucun paramètre importé.\n",
                       L"Preview only: no setting imported.\n"));
            return 0;
        }
        bool selected[kSetCount] = {};
        auto splitSelection = [&](const std::wstring& list,
                                  bool byNumber) -> bool {
            std::wstring parseError;
            if (!SelectImportKeys(list, byNumber, keys, presentCount, selected,
                                  parseError)) {
                CliError(L"%ls\n", parseError.c_str());
                return false;
            }
            return true;
        };
        if (onlySpecified) {
            if (!splitSelection(onlyList, false)) {
                return 1;
            }
            bool any = false;
            for (int k = 0; k < kSetCount; ++k) {
                any = any || selected[k];
            }
            if (!any) {
                CliError(T(L"Aucune clé sélectionnée avec --only.\n",
                           L"No key selected with --only.\n"));
                return 1;
            }
        } else if (selectAll || assumeYes) {
            for (int i = 0; i < presentCount; ++i) {
                selected[keys[i]] = true;
            }
        } else {
            CliPrint(T(
                L"Que voulez-vous importer ?\n"
                L"  a = tout, q = annuler, ou numéros séparés par des espaces/virgules\n"
                L"Choix : ",
                L"What do you want to import?\n"
                L"  a = all, q = cancel, or numbers separated by spaces/commas\n"
                L"Choice: "));
            std::wstring answer;
            if (!CliReadLine(answer)) {
                CliError(T(L"\nAucune entrée : import annulé.\n",
                           L"\nNo input: import cancelled.\n"));
                return 1;
            }
            answer = TrimText(answer);
            if (answer.empty() || _wcsicmp(answer.c_str(), L"q") == 0) {
                CliPrint(T(L"\nImport annulé.\n", L"\nImport cancelled.\n"));
                return 0;
            }
            if (_wcsicmp(answer.c_str(), L"a") == 0) {
                for (int i = 0; i < presentCount; ++i) {
                    selected[keys[i]] = true;
                }
            } else if (!splitSelection(answer, true)) {
                return 1;
            }
        }
        if ((selected[kSetThreshLow] || selected[kSetThreshHigh]) &&
            preview.present[kSetThreshLow] && preview.present[kSetThreshHigh]) {
            selected[kSetThreshLow] = true;
            selected[kSetThreshHigh] = true;
        }
        int count = 0;
        for (int k = 0; k < kSetCount; ++k) {
            if (selected[k] && preview.present[k]) {
                ++count;
            }
        }
        if (count == 0) {
            CliPrint(T(L"Import annulé.\n", L"Import cancelled.\n"));
            return 0;
        }
        CliPrint(T(L"Paramètres retenus (%d) :\n",
                   L"Selected settings (%d):\n"),
                 count);
        for (int key = 0; key < kSetCount; ++key) {
            if (!selected[key] || !preview.present[key]) {
                continue;
            }
            const std::wstring before =
                FormatSettingValue(key, preview.currentValue[key]);
            const std::wstring after =
                FormatSettingValue(key, preview.newValue[key]);
            CliPrint(L"  %ls (%ls) : %ls → %ls\n", kSettingLabels[key],
                     kSettingKeyNames[key], before.c_str(), after.c_str());
        }
        if (dryRun) {
            CliPrint(T(L"Aperçu seulement : aucun paramètre importé.\n",
                       L"Preview only: no setting imported.\n"));
            return 0;
        }
        if (!assumeYes) {
            CliPrint(T(L"Confirmer l'import de %d paramètre(s) ? [o/N] : ",
                       L"Confirm import of %d setting(s)? [y/N]: "),
                     count);
            std::wstring confirm;
            if (!CliReadLine(confirm)) {
                CliError(T(L"\nAucune entrée : import annulé.\n",
                           L"\nNo input: import cancelled.\n"));
                return 1;
            }
            confirm = TrimText(confirm);
            if (_wcsicmp(confirm.c_str(), L"o") != 0 &&
                _wcsicmp(confirm.c_str(), L"oui") != 0 &&
                _wcsicmp(confirm.c_str(), L"y") != 0 &&
                _wcsicmp(confirm.c_str(), L"yes") != 0) {
                CliPrint(T(L"\nImport annulé.\n", L"\nImport cancelled.\n"));
                return 0;
            }
        }
        if (!ApplyImportSelection(preview, selected, error)) {
            CliError(L"%ls\n", error.c_str());
            return 1;
        }
        Config cfg;
        {
            ConfigLock lock;
            LoadLanguageFromRegistry();
            cfg = LoadConfig();
        }
        CliWriteConfigAndApply(cfg);
        CliPrint(T(L"%d paramètre(s) importé(s) depuis : %ls\n",
                   L"%d setting(s) imported from: %ls\n"),
                 count, path);
        return 0;
    }

    CliError(T(L"Commande inconnue : %ls\n", L"Unknown command: %ls\n"),
             argv[1]);
    CliPrintUsage(STD_ERROR_HANDLE);
    return 1;
}
}  // namespace kbs
#endif
