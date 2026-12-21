// SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
// KeyBacklightSync.cpp — rétroéclairage du clavier synchronisé sur la luminosité
// de l'écran interne (WMI) via le pilote Lenovo EnergyDrv (\\.\EnergyDrv),
// minuteur d'extinction sur inactivité, icône de zone de notification et
// interface Win32 moderne (GDI+, thème clair/sombre, accent système).
//
// Reprend les principes de SoundIconHider : application Win32 native C++,
// réglages par utilisateur dans HKCU, aucun droit administrateur requis.

#include <windows.h>
#include <algorithm>
using std::max;
using std::min;
#include <atomic>
#include <objidl.h>
#include <propidl.h>
#include <gdiplus.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <wbemidl.h>

#include "KeyBacklightSyncVersion.h"
#include "Resource.h"
#include "UpdateCheck.h"

#include <cerrno>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {

using namespace Gdiplus;

// ---------------------------------------------------------------------------
// Constantes
// ---------------------------------------------------------------------------
constexpr wchar_t kRegSubKey[] = L"Software\\KeyBacklightSync";
constexpr wchar_t kRunKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValue[] = L"KeyBacklightSync";
constexpr wchar_t kMutexName[] = L"Local\\KeyBacklightSync";
constexpr wchar_t kWindowClass[] = L"KeyBacklightSyncWindow";
constexpr wchar_t kAppVersion[] = KEYBACKLIGHTSYNC_VERSION;

constexpr wchar_t kPersonalizeKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
constexpr wchar_t kAccentKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent";
constexpr wchar_t kDwmKey[] = L"Software\\Microsoft\\Windows\\DWM";

constexpr UINT kTrayCallback = WM_APP + 1;
constexpr UINT kMsgShow = WM_APP + 2;
constexpr UINT kMsgApplyBrightness = WM_APP + 3;
constexpr UINT kMsgBrightnessChanged = WM_APP + 4;
constexpr UINT kMsgActivity = WM_APP + 5;
constexpr UINT kMsgReload = WM_APP + 6;
constexpr UINT kMsgQuit = WM_APP + 7;
constexpr UINT kTrayIconId = 1;
constexpr UINT_PTR kTimerId = 1;

// Repli si l'abonnement WMI aux changements de luminosité échoue, et
// resynchronisation espacée quand il fonctionne.
constexpr ULONGLONG kScreenPollMs = 1000;
constexpr ULONGLONG kScreenResyncMs = 300000;
constexpr ULONGLONG kScreenSubscribeRetryMs = 60000;
// Vérification de secours du thème système/accent (WM_SETTINGCHANGE reste actif).
constexpr ULONGLONG kThemeCheckMs = 60000;
// Repli si l'état du capot n'est pas connu ou si l'abonnement a échoué.
constexpr ULONGLONG kLidPollMs = 5000;

// Interface \\.\EnergyDrv (Lenovo ACPI Virtual Power Controller).
constexpr wchar_t kEnergyDevice[] = L"\\\\.\\EnergyDrv";
constexpr DWORD kIoctlBacklight = 0x83102144;
constexpr uint32_t kFnCapability = 0x01;
constexpr uint32_t kFnStatus = 0x32;
constexpr uint32_t kKbdLevelValue[3] = {0x00033, 0x10033, 0x20033};
constexpr uint32_t kKbdStatusEnabled = 0x8000;

constexpr int kMinTimerSeconds = 5;
constexpr int kMaxTimerSeconds = 600;
constexpr int kTimerStepSeconds = 5;
constexpr int kThresholdStep = 5;
constexpr int kBrightnessStep = 5;

constexpr int kBrightPresetCount = 4;
constexpr int kBrightPresets[kBrightPresetCount] = {25, 50, 75, 100};

// Dimensions en unités 96 DPI (zone cliente).
constexpr int kClientWidth = 460;
constexpr int kClientHeight = 1076;
constexpr int kContentHeight = 1071;

enum class DiagError : DWORD {
    None = 0,
    ScreenWrite = 1,
    ScreenUnavailable = 2,
    ConfigWrite = 3,
    KeyboardHook = 4,
};
DiagError g_lastError = DiagError::None;

// Identifiants des contrôles.
constexpr int kIdSync = 101;
constexpr int kIdTimer = 102;
constexpr int kIdAutostart = 103;
constexpr int kIdThemeAuto = 104;
constexpr int kIdThemeLight = 105;
constexpr int kIdThemeDark = 106;
constexpr int kIdBrightDec = 107;
constexpr int kIdBrightInc = 108;
constexpr int kIdT1Dec = 109;
constexpr int kIdT1Inc = 110;
constexpr int kIdT2Dec = 111;
constexpr int kIdT2Inc = 112;
constexpr int kIdDelayDec = 113;
constexpr int kIdDelayInc = 114;
constexpr int kIdManualBase = 115;  // 115..117
constexpr int kIdMapBase = 118;     // 118..126
constexpr int kIdMouseActivity = 127;
constexpr int kIdExport = 128;
constexpr int kIdImport = 129;
constexpr int kIdLangAuto = 130;
constexpr int kIdLangFr = 131;
constexpr int kIdLangEn = 132;
constexpr int kIdAbout = 133;
constexpr int kIdReset = 134;
constexpr int kIdMax = 135;

// Identifiants du menu de la zone de notification.
constexpr UINT kMenuOpen = 1;
constexpr UINT kMenuSync = 2;
constexpr UINT kMenuTimer = 3;
constexpr UINT kMenuExit = 4;
constexpr UINT kMenuAbout = 5;
constexpr UINT kMenuBrightBase = 100;
constexpr UINT kMenuKbdBase = 200;

// Langue courante : 0 = auto (langue de Windows), 1 = français, 2 = anglais.
int g_langMode = 0;
bool g_english = false;

const wchar_t* T(const wchar_t* fr, const wchar_t* en) {
    return g_english ? en : fr;
}

void FormatWindowTitle(wchar_t* buffer, size_t count) {
    _snwprintf_s(buffer, count, _TRUNCATE,
                 T(L"KeyBacklight Sync %ls — rétroéclairage du clavier",
                   L"KeyBacklight Sync %ls — keyboard backlight"),
                 kAppVersion);
}

std::wstring BuildAboutText() {
    std::wstring text = L"KeyBacklight Sync ";
    text += kAppVersion;
    text += T(
        L"\nRétroéclairage du clavier synchronisé sur la luminosité de l'écran interne.\n\n"
        L"Application Win32/C++20, réglages dans HKCU, aucun droit administrateur.\n"
        L"Licence GPL-3.0-or-later — © 2026 Jean-Cyril Poiraud\n"
        L"https://github.com/JC-LGMS/KeyBacklightSync",
        L"\nKeyboard backlight synchronized with the internal screen brightness.\n\n"
        L"Win32/C++20 application, settings in HKCU, no administrator rights required.\n"
        L"GPL-3.0-or-later license — © 2026 Jean-Cyril Poiraud\n"
        L"https://github.com/JC-LGMS/KeyBacklightSync");
    return text;
}

// Tables de noms de niveaux localisées (indexables comme les anciens tableaux).
struct LevelNameTable {
    bool inlineLower;
    bool segment;
    const wchar_t* operator[](int level) const {
        level = level < 0 ? 0 : (level > 2 ? 2 : level);
        if (inlineLower) {
            static const wchar_t* const fr[3] = {L"éteint", L"niveau 1",
                                                 L"niveau 2"};
            static const wchar_t* const en[3] = {L"off", L"level 1",
                                                 L"level 2"};
            return (g_english ? en : fr)[level];
        }
        if (segment) {
            static const wchar_t* const fr[3] = {L"Éteint", L"Niv. 1",
                                                 L"Niv. 2"};
            static const wchar_t* const en[3] = {L"Off", L"Lvl 1", L"Lvl 2"};
            return (g_english ? en : fr)[level];
        }
        static const wchar_t* const fr[3] = {L"Éteint", L"Niveau 1",
                                             L"Niveau 2"};
        static const wchar_t* const en[3] = {L"Off", L"Level 1", L"Level 2"};
        return (g_english ? en : fr)[level];
    }
};
const LevelNameTable kLevelNames{false, false};
const LevelNameTable kLevelInlineNames{true, false};
const LevelNameTable kLevelSegmentNames{false, true};

// ---------------------------------------------------------------------------
// Configuration (HKCU\Software\KeyBacklightSync)
// ---------------------------------------------------------------------------
struct Config {
    bool syncEnabled = true;
    int levelLow = 0;   // écran <= threshLow
    int levelMid = 1;   // threshLow < écran <= threshHigh
    int levelHigh = 2;  // écran > threshHigh
    int threshLow = 25;
    int threshHigh = 60;
    bool timerEnabled = true;
    int timerSeconds = 30;
    bool mouseActivity = true;
    int manualLevel = 1;
    bool autostartWanted = false;
};

int ClampInt(int value, int lo, int hi) {
    return value < lo ? lo : (value > hi ? hi : value);
}

int SnapStep(int value, int lo, int hi, int step) {
    value = ClampInt(value, lo, hi);
    return ClampInt((value + step / 2) / step * step, lo, hi);
}

void NormalizeConfig(Config& c) {
    c.threshLow = SnapStep(c.threshLow, 0, 100, kThresholdStep);
    c.threshHigh = SnapStep(c.threshHigh, 0, 100, kThresholdStep);
    if (c.threshHigh < c.threshLow + kThresholdStep) {
        c.threshHigh = c.threshLow + kThresholdStep;
        if (c.threshHigh > 100) {
            c.threshHigh = 100;
            c.threshLow = 100 - kThresholdStep;
        }
    }
    c.levelLow = ClampInt(c.levelLow, 0, 2);
    c.levelMid = ClampInt(c.levelMid, 0, 2);
    c.levelHigh = ClampInt(c.levelHigh, 0, 2);
    c.timerSeconds = SnapStep(c.timerSeconds, kMinTimerSeconds,
                              kMaxTimerSeconds, kTimerStepSeconds);
    c.manualLevel = ClampInt(c.manualLevel, 0, 2);
}

void AdjustThreshLow(Config& c, int delta) {
    c.threshLow = ClampInt(c.threshLow + delta, 0,
                           c.threshHigh - kThresholdStep);
}

void AdjustThreshHigh(Config& c, int delta) {
    c.threshHigh = ClampInt(c.threshHigh + delta,
                            c.threshLow + kThresholdStep, 100);
}

void AdjustTimerSeconds(Config& c, int delta) {
    c.timerSeconds = ClampInt(c.timerSeconds + delta, kMinTimerSeconds,
                              kMaxTimerSeconds);
}

int MapLevel(const Config& c, int screenBrightness) {
    if (screenBrightness <= c.threshLow) {
        return c.levelLow;
    }
    if (screenBrightness <= c.threshHigh) {
        return c.levelMid;
    }
    return c.levelHigh;
}

DWORD ReadDword(const wchar_t* name, DWORD defaultValue = 0) {
    DWORD value = defaultValue;
    DWORD size = sizeof(value);
    DWORD type = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kRegSubKey, name, RRF_RT_REG_DWORD,
                     &type, &value, &size) != ERROR_SUCCESS) {
        return defaultValue;
    }
    return value;
}

bool WriteDword(const wchar_t* name, DWORD value) {
    return RegSetKeyValueW(HKEY_CURRENT_USER, kRegSubKey, name, REG_DWORD,
                           &value, sizeof(value)) == ERROR_SUCCESS;
}

const wchar_t* DiagErrorLabel(DiagError error) {
    switch (error) {
    case DiagError::ScreenWrite:
        return T(L"écriture luminosité (WMI)",
                 L"brightness write (WMI)");
    case DiagError::ScreenUnavailable:
        return T(L"luminosité indisponible (WMI)",
                 L"brightness unavailable (WMI)");
    case DiagError::ConfigWrite:
        return T(L"écriture configuration (HKCU)",
                 L"configuration write (HKCU)");
    case DiagError::KeyboardHook:
        return T(L"hook clavier refusé", L"keyboard hook refused");
    default:
        return T(L"aucune", L"none");
    }
}

DiagError LoadDiagError() {
    return static_cast<DiagError>(
        ClampInt(static_cast<int>(ReadDword(L"LastError", 0)), 0, 4));
}

void SetDiagError(DiagError error) {
    if (g_lastError == error) {
        return;
    }
    g_lastError = error;
    WriteDword(L"LastError", static_cast<DWORD>(error));
}

void ClearDiagError(DiagError error) {
    if (g_lastError == error) {
        SetDiagError(DiagError::None);
    }
}

// Sérialise les modifications de configuration entre processus (GUI + CLI).
struct ConfigLock {
    HANDLE handle = nullptr;
    bool owned = false;
    ConfigLock() {
        handle = CreateMutexW(nullptr, FALSE, L"Local\\KeyBacklightSyncConfig");
        if (handle) {
            const DWORD wait = WaitForSingleObject(handle, 2000);
            owned = (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED);
        }
    }
    ~ConfigLock() {
        if (handle) {
            if (owned) {
                ReleaseMutex(handle);
            }
            CloseHandle(handle);
        }
    }
    bool acquired() const { return owned; }
    ConfigLock(const ConfigLock&) = delete;
    ConfigLock& operator=(const ConfigLock&) = delete;
};

bool ResolveEnglish(int mode) {
    if (mode == 2) {
        return true;
    }
    if (mode == 1) {
        return false;
    }
    return PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_FRENCH;
}

void LoadLanguageFromRegistry() {
    g_langMode = ClampInt(static_cast<int>(ReadDword(L"Language", 0)), 0, 2);
    g_english = ResolveEnglish(g_langMode);
}

Config LoadConfig() {
    Config c;
    c.syncEnabled = ReadDword(L"SyncEnabled", 1) != 0;
    c.levelLow = static_cast<int>(ReadDword(L"LevelLow", 0));
    c.levelMid = static_cast<int>(ReadDword(L"LevelMid", 1));
    c.levelHigh = static_cast<int>(ReadDword(L"LevelHigh", 2));
    c.threshLow = static_cast<int>(ReadDword(L"ThreshLow", 25));
    c.threshHigh = static_cast<int>(ReadDword(L"ThreshHigh", 60));
    c.timerEnabled = ReadDword(L"TimerEnabled", 1) != 0;
    c.timerSeconds = static_cast<int>(ReadDword(L"TimerSeconds", 30));
    c.mouseActivity = ReadDword(L"MouseActivity", 1) != 0;
    c.manualLevel = static_cast<int>(ReadDword(L"ManualLevel", 1));
    NormalizeConfig(c);
    return c;
}

bool SaveConfig(const Config& c) {
    const Config previous = LoadConfig();
    const std::pair<const wchar_t*, DWORD> fields[] = {
        {L"SyncEnabled", static_cast<DWORD>(c.syncEnabled ? 1 : 0)},
        {L"LevelLow", static_cast<DWORD>(c.levelLow)},
        {L"LevelMid", static_cast<DWORD>(c.levelMid)},
        {L"LevelHigh", static_cast<DWORD>(c.levelHigh)},
        {L"ThreshLow", static_cast<DWORD>(c.threshLow)},
        {L"ThreshHigh", static_cast<DWORD>(c.threshHigh)},
        {L"TimerEnabled", static_cast<DWORD>(c.timerEnabled ? 1 : 0)},
        {L"TimerSeconds", static_cast<DWORD>(c.timerSeconds)},
        {L"MouseActivity", static_cast<DWORD>(c.mouseActivity ? 1 : 0)},
        {L"ManualLevel", static_cast<DWORD>(c.manualLevel)},
    };
    const DWORD oldValues[] = {
        static_cast<DWORD>(previous.syncEnabled ? 1 : 0),
        static_cast<DWORD>(previous.levelLow),
        static_cast<DWORD>(previous.levelMid),
        static_cast<DWORD>(previous.levelHigh),
        static_cast<DWORD>(previous.threshLow),
        static_cast<DWORD>(previous.threshHigh),
        static_cast<DWORD>(previous.timerEnabled ? 1 : 0),
        static_cast<DWORD>(previous.timerSeconds),
        static_cast<DWORD>(previous.mouseActivity ? 1 : 0),
        static_cast<DWORD>(previous.manualLevel),
    };
    const size_t fieldCount = sizeof(fields) / sizeof(fields[0]);
    for (size_t i = 0; i < fieldCount; ++i) {
        if (!WriteDword(fields[i].first, fields[i].second)) {
            for (size_t j = 0; j < i; ++j) {
                WriteDword(fields[j].first, oldValues[j]);
            }
            return false;
        }
    }
    return true;
}

bool ResetAllSettings(std::wstring& error) {
    ConfigLock lock;
    error = T(L"Impossible d'enregistrer la configuration.",
              L"Cannot save configuration.");
    if (!lock.acquired()) {
        return false;
    }
    const Config oldCfg = LoadConfig();
    const int oldTheme =
        ClampInt(static_cast<int>(ReadDword(L"GuiTheme", 0)), 0, 2);
    const int oldLang =
        ClampInt(static_cast<int>(ReadDword(L"Language", 0)), 0, 2);
    const DWORD oldLastError = ReadDword(L"LastError", 0);
    Config defaults;
    NormalizeConfig(defaults);
    if (!SaveConfig(defaults)) {
        return false;
    }
    if (!WriteDword(L"GuiTheme", 0)) {
        SaveConfig(oldCfg);
        return false;
    }
    if (!WriteDword(L"Language", 0)) {
        SaveConfig(oldCfg);
        WriteDword(L"GuiTheme", static_cast<DWORD>(oldTheme));
        return false;
    }
    if (!WriteDword(L"LastError", 0)) {
        SaveConfig(oldCfg);
        WriteDword(L"GuiTheme", static_cast<DWORD>(oldTheme));
        WriteDword(L"Language", static_cast<DWORD>(oldLang));
        WriteDword(L"LastError", oldLastError);
        return false;
    }
    error.clear();
    return true;
}

// ---------------------------------------------------------------------------
// Export / import des paramètres (fichier texte clé=valeur, section INI)
// ---------------------------------------------------------------------------
std::wstring WidenUtf8(const std::string& text) {
    if (text.empty()) {
        return L"";
    }
    const int n = MultiByteToWideChar(CP_UTF8, 0, text.data(),
                                      static_cast<int>(text.size()), nullptr, 0);
    if (n <= 0) {
        return L"";
    }
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        &out[0], n);
    return out;
}

template <typename CharT>
std::basic_string<CharT> TrimText(const std::basic_string<CharT>& text) {
    size_t begin = 0;
    size_t end = text.size();
    auto isSpace = [](CharT c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    };
    while (begin < end && isSpace(text[begin])) {
        ++begin;
    }
    while (end > begin && isSpace(text[end - 1])) {
        --end;
    }
    return text.substr(begin, end - begin);
}

template <typename CharT>
bool ParseIntText(const CharT* text, int& value) {
    if (!text || !*text) {
        return false;
    }
    errno = 0;
    CharT* end = nullptr;
    long parsed = 0;
    if constexpr (std::is_same_v<CharT, wchar_t>) {
        parsed = wcstol(text, &end, 10);
    } else {
        parsed = strtol(text, &end, 10);
    }
    if (errno == ERANGE || end == text || *end != 0 || parsed < -100000 ||
        parsed > 100000) {
        return false;
    }
    value = static_cast<int>(parsed);
    return true;
}

bool ReadAllTextFile(const std::wstring& path, std::string& out,
                     std::wstring& error) {
    HANDLE handle =
        CreateFileW(path.c_str(), GENERIC_READ,
                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        error = T(L"Impossible d'ouvrir le fichier : ",
                  L"Cannot open file: ") + path;
        return false;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(handle, &size) || size.QuadPart < 0 ||
        size.QuadPart > (16LL << 20)) {
        CloseHandle(handle);
        error = T(L"Fichier illisible ou trop volumineux (> 16 Mo) : ",
                  L"Unreadable file or too large (> 16 MB): ") + path;
        return false;
    }
    out.assign(static_cast<size_t>(size.QuadPart), '\0');
    size_t offset = 0;
    bool ok = true;
    while (offset < out.size()) {
        const size_t remaining = out.size() - offset;
        const DWORD chunk = static_cast<DWORD>(remaining > 65536 ? 65536
                                                                 : remaining);
        DWORD got = 0;
        if (!ReadFile(handle, &out[offset], chunk, &got, nullptr)) {
            ok = false;
            break;
        }
        if (got == 0) {
            break;
        }
        offset += got;
    }
    CloseHandle(handle);
    out.resize(offset);
    if (!ok) {
        error = T(L"Erreur de lecture du fichier : ",
                  L"Error reading file: ") + path;
        return false;
    }
    // Retire un éventuel BOM UTF-8.
    if (out.size() >= 3 && static_cast<unsigned char>(out[0]) == 0xEF &&
        static_cast<unsigned char>(out[1]) == 0xBB &&
        static_cast<unsigned char>(out[2]) == 0xBF) {
        out.erase(0, 3);
    }
    return true;
}

bool ExportSettingsFile(const std::wstring& path, std::wstring& error) {
    Config c;
    int theme = 0;
    int language = 0;
    {
        ConfigLock lock;
        if (!lock.acquired()) {
            error = T(L"Impossible de lire la configuration.",
                      L"Cannot read configuration.");
            return false;
        }
        c = LoadConfig();
        theme = ClampInt(static_cast<int>(ReadDword(L"GuiTheme", 0)), 0, 2);
        language = ClampInt(static_cast<int>(ReadDword(L"Language", 0)), 0, 2);
    }
    char buffer[1024];
    const int length = snprintf(
        buffer, sizeof(buffer),
        "; KeyBacklight Sync - exported settings (v1)\r\n"
        "[KeyBacklightSync]\r\n"
        "SyncEnabled=%d\r\n"
        "LevelLow=%d\r\n"
        "LevelMid=%d\r\n"
        "LevelHigh=%d\r\n"
        "ThreshLow=%d\r\n"
        "ThreshHigh=%d\r\n"
        "TimerEnabled=%d\r\n"
        "TimerSeconds=%d\r\n"
        "MouseActivity=%d\r\n"
        "ManualLevel=%d\r\n"
        "GuiTheme=%d\r\n"
        "Language=%d\r\n",
        c.syncEnabled ? 1 : 0, c.levelLow, c.levelMid, c.levelHigh,
        c.threshLow, c.threshHigh, c.timerEnabled ? 1 : 0, c.timerSeconds,
        c.mouseActivity ? 1 : 0, c.manualLevel, theme, language);
    if (length <= 0 || length >= static_cast<int>(sizeof(buffer))) {
        error = T(L"Erreur interne lors de la génération du fichier.",
                  L"Internal error while generating the file.");
        return false;
    }
    // Écriture atomique : fichier temporaire voisin puis remplacement.
    const std::wstring tempPath = path + L".tmp";
    HANDLE handle =
        CreateFileW(tempPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        error = T(L"Impossible d'écrire le fichier : ",
                  L"Cannot write file: ") + path;
        return false;
    }
    DWORD written = 0;
    const BOOL ok =
        WriteFile(handle, buffer, static_cast<DWORD>(length), &written, nullptr);
    if (ok) {
        FlushFileBuffers(handle);
    }
    CloseHandle(handle);
    if (!ok || written != static_cast<DWORD>(length)) {
        DeleteFileW(tempPath.c_str());
        error = T(L"Erreur d'écriture du fichier : ",
                  L"Error writing file: ") + path;
        return false;
    }
    if (!MoveFileExW(tempPath.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tempPath.c_str());
        error = T(L"Impossible de remplacer le fichier : ",
                  L"Cannot replace file: ") + path;
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Modèle d'import : aperçu (valeurs actuelles → nouvelles) et sélection
// ---------------------------------------------------------------------------
enum SettingKey {
    kSetSyncEnabled = 0,
    kSetLevelLow,
    kSetLevelMid,
    kSetLevelHigh,
    kSetThreshLow,
    kSetThreshHigh,
    kSetTimerEnabled,
    kSetTimerSeconds,
    kSetMouseActivity,
    kSetManualLevel,
    kSetGuiTheme,
    kSetLanguage,
    kSetCount
};

const wchar_t* const kSettingKeyNames[kSetCount] = {
    L"SyncEnabled",  L"LevelLow",     L"LevelMid",     L"LevelHigh",
    L"ThreshLow",    L"ThreshHigh",   L"TimerEnabled", L"TimerSeconds",
    L"MouseActivity", L"ManualLevel", L"GuiTheme",     L"Language"};

struct SettingLabelTable {
    const wchar_t* operator[](int key) const {
        switch (key) {
        case kSetSyncEnabled:
            return T(L"Suivi écran → clavier", L"Screen → keyboard sync");
        case kSetLevelLow:
            return T(L"Niveau clavier (plage basse)",
                     L"Keyboard level (low range)");
        case kSetLevelMid:
            return T(L"Niveau clavier (plage moyenne)",
                     L"Keyboard level (middle range)");
        case kSetLevelHigh:
            return T(L"Niveau clavier (plage haute)",
                     L"Keyboard level (high range)");
        case kSetThreshLow:
            return T(L"Seuil bas", L"Low threshold");
        case kSetThreshHigh:
            return T(L"Seuil haut", L"High threshold");
        case kSetTimerEnabled:
            return T(L"Minuteur d'extinction", L"Back-off timer");
        case kSetTimerSeconds:
            return T(L"Délai d'inactivité", L"Inactivity delay");
        case kSetMouseActivity:
            return T(L"La souris compte comme activité",
                     L"Mouse counts as activity");
        case kSetManualLevel:
            return T(L"Niveau manuel du clavier", L"Manual keyboard level");
        case kSetGuiTheme:
            return T(L"Thème", L"Theme");
        case kSetLanguage:
            return T(L"Langue", L"Language");
        default:
            return L"";
        }
    }
};
const SettingLabelTable kSettingLabels{};

struct ImportPreview {
    bool present[kSetCount] = {};
    int currentValue[kSetCount] = {};
    int newValue[kSetCount] = {};
};

int SettingValueFromConfig(const Config& cfg, int theme, int lang, int key) {
    switch (key) {
    case kSetSyncEnabled:
        return cfg.syncEnabled ? 1 : 0;
    case kSetLevelLow:
        return cfg.levelLow;
    case kSetLevelMid:
        return cfg.levelMid;
    case kSetLevelHigh:
        return cfg.levelHigh;
    case kSetThreshLow:
        return cfg.threshLow;
    case kSetThreshHigh:
        return cfg.threshHigh;
    case kSetTimerEnabled:
        return cfg.timerEnabled ? 1 : 0;
    case kSetTimerSeconds:
        return cfg.timerSeconds;
    case kSetMouseActivity:
        return cfg.mouseActivity ? 1 : 0;
    case kSetManualLevel:
        return cfg.manualLevel;
    case kSetGuiTheme:
        return theme;
    case kSetLanguage:
        return lang;
    default:
        return 0;
    }
}

void SetConfigValue(Config& cfg, int& theme, int& lang, int key, int value) {
    switch (key) {
    case kSetSyncEnabled:
        cfg.syncEnabled = value != 0;
        break;
    case kSetLevelLow:
        cfg.levelLow = value;
        break;
    case kSetLevelMid:
        cfg.levelMid = value;
        break;
    case kSetLevelHigh:
        cfg.levelHigh = value;
        break;
    case kSetThreshLow:
        cfg.threshLow = value;
        break;
    case kSetThreshHigh:
        cfg.threshHigh = value;
        break;
    case kSetTimerEnabled:
        cfg.timerEnabled = value != 0;
        break;
    case kSetTimerSeconds:
        cfg.timerSeconds = value;
        break;
    case kSetMouseActivity:
        cfg.mouseActivity = value != 0;
        break;
    case kSetManualLevel:
        cfg.manualLevel = value;
        break;
    case kSetGuiTheme:
        theme = value;
        break;
    case kSetLanguage:
        lang = value;
        break;
    default:
        break;
    }
}

std::wstring FormatSettingValue(int key, int value) {
    wchar_t buffer[64];
    switch (key) {
    case kSetSyncEnabled:
    case kSetTimerEnabled:
    case kSetMouseActivity:
        return value ? T(L"activé (1)", L"enabled (1)")
                     : T(L"désactivé (0)", L"disabled (0)");
    case kSetLevelLow:
    case kSetLevelMid:
    case kSetLevelHigh:
    case kSetManualLevel:
        _snwprintf_s(buffer, _TRUNCATE, L"%d (%ls)", value,
                     kLevelNames[ClampInt(value, 0, 2)]);
        return buffer;
    case kSetThreshLow:
    case kSetThreshHigh:
        _snwprintf_s(buffer, _TRUNCATE, L"%d %%", value);
        return buffer;
    case kSetTimerSeconds:
        _snwprintf_s(buffer, _TRUNCATE, L"%d s", value);
        return buffer;
    case kSetGuiTheme: {
        const wchar_t* name =
            value == 1 ? T(L"clair", L"light")
                       : value == 2 ? T(L"sombre", L"dark") : L"auto";
        _snwprintf_s(buffer, _TRUNCATE, L"%d (%ls)", value, name);
        return buffer;
    }
    case kSetLanguage: {
        const wchar_t* name =
            value == 1 ? T(L"français", L"French")
                       : value == 2 ? L"English" : L"auto";
        _snwprintf_s(buffer, _TRUNCATE, L"%d (%ls)", value, name);
        return buffer;
    }
    default:
        return L"?";
    }
}

// Analyse le contenu d'un import sans toucher au registre (testable).
bool ParseImportData(const std::string& data, const Config& currentCfg,
                     int currentTheme, int currentLang, ImportPreview& preview,
                     std::wstring& error) {
    preview = ImportPreview{};
    for (int key = 0; key < kSetCount; ++key) {
        preview.currentValue[key] =
            SettingValueFromConfig(currentCfg, currentTheme, currentLang, key);
    }
    Config raw = currentCfg;
    int theme = currentTheme;
    int lang = currentLang;
    int recognized = 0;
    int lineNo = 0;
    size_t pos = 0;
    for (;;) {
        const size_t end = data.find('\n', pos);
        std::string line =
            data.substr(pos, end == std::string::npos ? std::string::npos
                                                      : end - pos);
        ++lineNo;
        line = TrimText(line);
        const size_t eq = line.find('=');
        if (!line.empty() && line[0] != ';' && line[0] != '#' &&
            line[0] != '[' && eq != std::string::npos) {
            const std::string keyText = TrimText(line.substr(0, eq));
            const std::string valText = TrimText(line.substr(eq + 1));
            const std::wstring wideKey = WidenUtf8(keyText);
            int keyIndex = -1;
            for (int i = 0; i < kSetCount; ++i) {
                if (_wcsicmp(wideKey.c_str(), kSettingKeyNames[i]) == 0) {
                    keyIndex = i;
                    break;
                }
            }
            if (keyIndex >= 0) {
                int number = 0;
                auto badValue = [&](const wchar_t* expected) {
                    error = T(L"Valeur invalide pour ", L"Invalid value for ") +
                            wideKey + T(L" (ligne ", L" (line ") +
                            std::to_wstring(lineNo) +
                            T(L", attendu : ", L", expected: ") + expected +
                            L").";
                    return false;
                };
                const bool ok = ParseIntText(valText.c_str(), number);
                switch (keyIndex) {
                case kSetSyncEnabled:
                case kSetTimerEnabled:
                case kSetMouseActivity:
                    if (!ok || (number != 0 && number != 1)) {
                        return badValue(T(L"0 ou 1", L"0 or 1"));
                    }
                    break;
                case kSetLevelLow:
                case kSetLevelMid:
                case kSetLevelHigh:
                case kSetManualLevel:
                case kSetGuiTheme:
                case kSetLanguage:
                    if (!ok || number < 0 || number > 2) {
                        return badValue(T(L"0, 1 ou 2", L"0, 1 or 2"));
                    }
                    break;
                case kSetThreshLow:
                case kSetThreshHigh:
                    if (!ok || number < 0 || number > 100) {
                        return badValue(T(L"0 à 100", L"0 to 100"));
                    }
                    break;
                case kSetTimerSeconds:
                    if (!ok || number < kMinTimerSeconds ||
                        number > kMaxTimerSeconds) {
                        return badValue(T(L"5 à 600", L"5 to 600"));
                    }
                    break;
                default:
                    break;
                }
                SetConfigValue(raw, theme, lang, keyIndex, number);
                preview.present[keyIndex] = true;
                ++recognized;
            }
            // Clé inconnue : ignorée (compatibilité future).
        }
        if (end == std::string::npos) {
            break;
        }
        pos = end + 1;
    }
    if (recognized == 0) {
        error = T(L"Aucun paramètre KeyBacklight Sync reconnu dans ce fichier.",
                  L"No KeyBacklight Sync setting recognized in this file.");
        return false;
    }
    // Les deux seuils forment une paire liée : dès que l'un est dans le
    // fichier, les deux sont présentés et appliqués ensemble (la
    // normalisation peut déplacer l'autre).
    if (preview.present[kSetThreshLow] || preview.present[kSetThreshHigh]) {
        preview.present[kSetThreshLow] = true;
        preview.present[kSetThreshHigh] = true;
    }
    Config normalized = raw;
    NormalizeConfig(normalized);
    for (int key = 0; key < kSetCount; ++key) {
        preview.newValue[key] =
            SettingValueFromConfig(normalized, theme, lang, key);
    }
    return true;
}

// Lit et valide le fichier sans rien écrire. Remplit l'aperçu (valeurs
// actuelles et nouvelles valeurs effectives après normalisation).
bool ParseImportFile(const std::wstring& path, ImportPreview& preview,
                     std::wstring& error) {
    std::string data;
    if (!ReadAllTextFile(path, data, error)) {
        return false;
    }
    Config currentCfg;
    int currentTheme = 0;
    int currentLang = 0;
    {
        ConfigLock lock;
        if (!lock.acquired()) {
            error = T(L"Impossible de lire la configuration.",
                      L"Cannot read configuration.");
            return false;
        }
        currentCfg = LoadConfig();
        currentTheme =
            ClampInt(static_cast<int>(ReadDword(L"GuiTheme", 0)), 0, 2);
        currentLang =
            ClampInt(static_cast<int>(ReadDword(L"Language", 0)), 0, 2);
    }
    return ParseImportData(data, currentCfg, currentTheme, currentLang,
                           preview, error);
}

// Applique la sélection à une configuration en mémoire (sans registre) :
// les deux seuils sont appliqués ensemble dès que l'un est sélectionné.
void ApplyImportToConfig(const ImportPreview& preview,
                         const bool selected[kSetCount], Config& cfg, int& theme,
                         int& lang) {
    const bool thresholdsSelected =
        (selected[kSetThreshLow] && preview.present[kSetThreshLow]) ||
        (selected[kSetThreshHigh] && preview.present[kSetThreshHigh]);
    for (int key = 0; key < kSetCount; ++key) {
        if (!preview.present[key]) {
            continue;
        }
        bool use = selected[key];
        if (thresholdsSelected &&
            (key == kSetThreshLow || key == kSetThreshHigh)) {
            use = true;
        }
        if (use) {
            SetConfigValue(cfg, theme, lang, key, preview.newValue[key]);
        }
    }
    NormalizeConfig(cfg);
}

// Écrit uniquement les paramètres sélectionnés (et présents dans le fichier).
bool ApplyImportSelection(const ImportPreview& preview,
                          const bool selected[kSetCount],
                          std::wstring& error) {
    ConfigLock lock;
    if (!lock.acquired()) {
        SetDiagError(DiagError::ConfigWrite);
        error = T(L"Impossible d'enregistrer la configuration.",
                  L"Cannot save configuration.");
        return false;
    }
    const Config oldCfg = LoadConfig();
    int theme = ClampInt(static_cast<int>(ReadDword(L"GuiTheme", 0)), 0, 2);
    int lang = ClampInt(static_cast<int>(ReadDword(L"Language", 0)), 0, 2);
    const int oldTheme = theme;
    const int oldLang = lang;
    Config cfg = oldCfg;
    ApplyImportToConfig(preview, selected, cfg, theme, lang);
    const bool themeSelected =
        preview.present[kSetGuiTheme] && selected[kSetGuiTheme];
    const bool langSelected =
        preview.present[kSetLanguage] && selected[kSetLanguage];
    error = T(L"Impossible d'enregistrer la configuration.",
              L"Cannot save configuration.");
    if (!SaveConfig(cfg)) {
        SetDiagError(DiagError::ConfigWrite);
        return false;
    }
    if (themeSelected && !WriteDword(L"GuiTheme", static_cast<DWORD>(theme))) {
        SaveConfig(oldCfg);
        SetDiagError(DiagError::ConfigWrite);
        return false;
    }
    if (langSelected && !WriteDword(L"Language", static_cast<DWORD>(lang))) {
        SaveConfig(oldCfg);
        if (themeSelected) {
            WriteDword(L"GuiTheme", static_cast<DWORD>(oldTheme));
        }
        SetDiagError(DiagError::ConfigWrite);
        return false;
    }
    ClearDiagError(DiagError::ConfigWrite);
    error.clear();
    return true;
}

// ---------------------------------------------------------------------------
// Thème : clair/sombre (Auto = réglage Windows) + couleur d'accentuation
// ---------------------------------------------------------------------------
struct Theme {
    bool dark = false;
    COLORREF accentBase = RGB(0, 103, 192);
    COLORREF bg = RGB(243, 243, 243);
    COLORREF card = RGB(255, 255, 255);
    COLORREF border = RGB(224, 224, 224);
    COLORREF text = RGB(26, 26, 26);
    COLORREF muted = RGB(96, 96, 96);
    COLORREF accent = RGB(0, 103, 192);
    COLORREF onAccent = RGB(255, 255, 255);
    COLORREF green = RGB(15, 123, 15);
    COLORREF switchOff = RGB(234, 234, 234);
    COLORREF switchOffBorder = RGB(178, 178, 178);
    COLORREF switchKnob = RGB(92, 92, 92);
};

COLORREF MixColor(COLORREF a, COLORREF b, int percentB) {
    const int pa = 100 - percentB;
    return RGB((GetRValue(a) * pa + GetRValue(b) * percentB) / 100,
               (GetGValue(a) * pa + GetGValue(b) * percentB) / 100,
               (GetBValue(a) * pa + GetBValue(b) * percentB) / 100);
}

int Luma(COLORREF c) {
    return (GetRValue(c) * 299 + GetGValue(c) * 587 + GetBValue(c) * 114) /
           1000;
}

bool SystemUsesDarkTheme() {
    DWORD value = 1;
    DWORD size = sizeof(value);
    DWORD type = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kPersonalizeKey, L"AppsUseLightTheme",
                     RRF_RT_REG_DWORD, &type, &value, &size) != ERROR_SUCCESS) {
        return false;
    }
    return value == 0;
}

COLORREF SystemAccentColor() {
    DWORD value = 0;
    DWORD size = sizeof(value);
    DWORD type = 0;
    // AccentColorMenu est stocké en 0xAABBGGRR (COLORREF).
    if (RegGetValueW(HKEY_CURRENT_USER, kAccentKey, L"AccentColorMenu",
                     RRF_RT_REG_DWORD, &type, &value, &size) == ERROR_SUCCESS &&
        (value & 0xFFFFFF) != 0) {
        return RGB(value & 0xFF, (value >> 8) & 0xFF, (value >> 16) & 0xFF);
    }
    size = sizeof(value);
    // Repli : ColorizationColor du DWM, stocké en 0xAARRGGBB.
    if (RegGetValueW(HKEY_CURRENT_USER, kDwmKey, L"ColorizationColor",
                     RRF_RT_REG_DWORD, &type, &value, &size) == ERROR_SUCCESS) {
        const COLORREF color =
            RGB((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF);
        if ((color & 0xFFFFFF) != 0) {
            return color;
        }
    }
    return RGB(0, 103, 192);
}

// ---------------------------------------------------------------------------
// État global
// ---------------------------------------------------------------------------
struct Engine {
    bool kbdAvailable = false;
    bool screenValid = false;
    int screenBrightness = -1;
    int appliedLevel = -1;
    bool idleOff = false;
    // Capot / écran interne : la gestion du clavier n'est active que s'il est ouvert.
    bool lidOpen = true;
    bool lidKnown = true;
    ULONGLONG idleSinceMs = 0;
    ULONGLONG lastActivityMs = 0;
    ULONGLONG lastScreenPollMs = 0;
};

// Instantané compact de l'état affiché, comparé sans allocation à chaque tick.
struct UiState {
    int syncEnabled = 0;
    int levelLow = 0, levelMid = 0, levelHigh = 0;
    int threshLow = 0, threshHigh = 0;
    int timerEnabled = 0, timerSeconds = 0, mouseActivity = 0;
    int manualLevel = 0, autostartWanted = 0;
    int themeMode = 0, dark = 0, accent = 0;
    int kbdAvailable = 0, screenValid = 0, screenBrightness = 0;
    int appliedLevel = 0, idleOff = 0, lidOpen = 0, lidKnown = 0;
    int langMode = 0, english = 0, keyboardHook = 0;
    int wmiState = 0, lastError = 0;
    bool operator==(const UiState& o) const {
        return std::tie(syncEnabled, levelLow, levelMid, levelHigh, threshLow,
                        threshHigh, timerEnabled, timerSeconds, mouseActivity,
                        manualLevel, autostartWanted, themeMode, dark, accent,
                        kbdAvailable, screenValid, screenBrightness,
                        appliedLevel, idleOff, lidOpen, lidKnown, langMode,
                        english, keyboardHook, wmiState, lastError) ==
               std::tie(o.syncEnabled, o.levelLow, o.levelMid, o.levelHigh,
                        o.threshLow, o.threshHigh, o.timerEnabled,
                        o.timerSeconds, o.mouseActivity, o.manualLevel,
                        o.autostartWanted, o.themeMode, o.dark, o.accent,
                        o.kbdAvailable, o.screenValid, o.screenBrightness,
                        o.appliedLevel, o.idleOff, o.lidOpen, o.lidKnown,
                        o.langMode, o.english, o.keyboardHook, o.wmiState,
                        o.lastError);
    }
};

struct NamesState {
    int syncEnabled = 0, timerEnabled = 0, mouseActivity = 0;
    int autostartWanted = 0, english = 0;
    bool operator==(const NamesState& o) const {
        return std::tie(syncEnabled, timerEnabled, mouseActivity,
                        autostartWanted, english) ==
               std::tie(o.syncEnabled, o.timerEnabled, o.mouseActivity,
                        o.autostartWanted, o.english);
    }
};

struct App {
    HWND window = nullptr;
    HWND controls[kIdMax] = {};
    HFONT fontCardTitle = nullptr;
    HFONT fontSmall = nullptr;
    HFONT fontLabel = nullptr;
    HFONT fontValue = nullptr;
    HFONT fontSegment = nullptr;
    Theme theme;
    int themeMode = 0;
    bool themeReady = false;
    int dpi = 96;
    Config cfg;
    Engine engine;
    HHOOK keyboardHook = nullptr;
    bool rawMouseRegistered = false;
    HPOWERNOTIFY lidNotify = nullptr;
    bool guiCreated = false;
    HICON trayIcon = nullptr;
    bool trayAdded = false;
    UINT taskbarCreatedMsg = 0;
    bool quitting = false;
    bool startHidden = false;
    int pendingBrightness = -1;
    UiState lastState;
    bool hasLastState = false;
    NamesState lastNamesState;
    bool hasNamesState = false;
    std::wstring trayTip;
    std::wstring lastTrayTip;
    bool trayTipSent = false;
    ULONGLONG lastThemeCheckMs = 0;
    ULONGLONG lastLidPollMs = 0;
    ULONGLONG lastWmiSubscribeRetryMs = 0;
    int scrollY = 0;
};

App g;

void Refresh(bool forceGui = false);
void RefreshTheme();
void ScheduleNextTimer();
void ReloadFromRegistry();
void EnsureGuiCreated();
void ShowThemedMessage(HWND owner, const std::wstring& message, bool error,
                       const wchar_t* title = nullptr,
                       bool showProjectLink = false,
                       bool showUpdateCheck = false);

int Px(int value) {
    return MulDiv(value, g.dpi, 96);
}

Color GdiColor(COLORREF color, BYTE alpha = 255) {
    return Color(alpha, GetRValue(color), GetGValue(color), GetBValue(color));
}

void BuildTheme(bool dark, COLORREF accentBase) {
    Theme t;
    t.dark = dark;
    t.accentBase = accentBase;
    // En thème sombre, l'accent système est éclairci pour rester lisible.
    t.accent = dark ? MixColor(accentBase, RGB(255, 255, 255), 22)
                    : accentBase;
    t.onAccent = Luma(t.accent) > 150 ? RGB(20, 20, 20) : RGB(255, 255, 255);
    if (dark) {
        t.bg = RGB(28, 28, 28);
        t.card = RGB(40, 40, 40);
        t.border = RGB(64, 64, 64);
        t.text = RGB(240, 240, 240);
        t.muted = RGB(170, 170, 170);
        t.green = RGB(108, 203, 119);
        t.switchOff = RGB(70, 70, 70);
        t.switchOffBorder = RGB(105, 105, 105);
        t.switchKnob = RGB(200, 200, 200);
    } else {
        t.bg = RGB(243, 243, 243);
        t.card = RGB(255, 255, 255);
        t.border = RGB(224, 224, 224);
        t.text = RGB(26, 26, 26);
        t.muted = RGB(96, 96, 96);
        t.green = RGB(15, 123, 15);
        t.switchOff = RGB(234, 234, 234);
        t.switchOffBorder = RGB(178, 178, 178);
        t.switchKnob = RGB(92, 92, 92);
    }
    g.theme = t;
    g.themeReady = true;
}

// Relit le thème système et l'accent pour le mode mémorisé (g.themeMode) ;
// true si changement. Aucune lecture de registre GuiTheme ici.
bool ComputeTheme() {
    const int mode = (g.themeMode < 0 || g.themeMode > 2) ? 0 : g.themeMode;
    const bool dark = mode == 2 || (mode == 0 && SystemUsesDarkTheme());
    const COLORREF accentBase = SystemAccentColor();
    const bool changed = !g.themeReady || g.theme.dark != dark ||
                         g.theme.accentBase != accentBase;
    if (changed) {
        BuildTheme(dark, accentBase);
    }
    return changed;
}

HRESULT SetDwmAttribute(HWND hwnd, DWORD attribute, LPCVOID value, DWORD size) {
    using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    static DwmSetWindowAttributeFn setAttribute = []() {
        HMODULE dwmapi = LoadLibraryW(L"dwmapi.dll");
        return dwmapi ? reinterpret_cast<DwmSetWindowAttributeFn>(
                            GetProcAddress(dwmapi, "DwmSetWindowAttribute"))
                      : nullptr;
    }();
    return setAttribute ? setAttribute(hwnd, attribute, value, size)
                        : static_cast<HRESULT>(E_NOTIMPL);
}

void ApplyDarkTitleBar(HWND hwnd) {
    const BOOL dark = g.theme.dark ? TRUE : FALSE;
    // 20 = DWMWA_USE_IMMERSIVE_DARK_MODE (barre de titre sombre/clair).
    SetDwmAttribute(hwnd, 20, &dark, sizeof(dark));
}

// ---------------------------------------------------------------------------
// Luminosité de l'écran interne (WMI root\wmi)
// ---------------------------------------------------------------------------
struct Bstr {
    BSTR value = nullptr;
    explicit Bstr(const wchar_t* text) : value(SysAllocString(text)) {}
    ~Bstr() {
        if (value) {
            SysFreeString(value);
        }
    }
    Bstr(const Bstr&) = delete;
    Bstr& operator=(const Bstr&) = delete;
    operator BSTR() const { return value; }
};

class ScreenBrightness {
public:
    // CoInitializeEx doit avoir été appelé par l'appelant.
    bool Init() {
        if (services_) {
            return true;
        }
        CoInitializeSecurity(nullptr, -1, nullptr, nullptr,
                             RPC_C_AUTHN_LEVEL_DEFAULT,
                             RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE,
                             nullptr);
        IWbemLocator* locator = nullptr;
        HRESULT hr = CoCreateInstance(CLSID_WbemLocator, nullptr,
                                      CLSCTX_INPROC_SERVER, IID_IWbemLocator,
                                      reinterpret_cast<void**>(&locator));
        if (FAILED(hr) || !locator) {
            return false;
        }
        Bstr ns(L"ROOT\\WMI");
        hr = locator->ConnectServer(ns, nullptr, nullptr, nullptr, 0, nullptr,
                                    nullptr, &services_);
        locator->Release();
        if (FAILED(hr) || !services_) {
            services_ = nullptr;
            return false;
        }
        hr = CoSetProxyBlanket(services_, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE,
                               nullptr, RPC_C_AUTHN_LEVEL_CALL,
                               RPC_C_IMP_LEVEL_IMPERSONATE, nullptr,
                               EOAC_NONE);
        if (FAILED(hr)) {
            services_->Release();
            services_ = nullptr;
            return false;
        }
        return true;
    }

    void Shutdown() {
        Unsubscribe();
        if (services_) {
            services_->Release();
            services_ = nullptr;
        }
    }

    // S'abonne aux modifications de WmiMonitorBrightness : le service WMI
    // surveille (WITHIN 1) et ne réveille le processus que lorsque la valeur
    // change, au lieu d'une requête WQL par seconde dans notre processus.
    bool Subscribe(HWND window) {
        if (subscribed_ || !services_ || !window) {
            return subscribed_;
        }
        eventWindow_.store(window);
        eventFailed_ = 0;
        InterlockedExchange(&eventBrightness_, -1);
        sink_ = new Sink(this);
        Bstr wql(L"WQL");
        Bstr query(
            L"SELECT * FROM __InstanceModificationEvent WITHIN 1 "
            L"WHERE TargetInstance ISA 'WmiMonitorBrightness'");
        HRESULT hr = services_->ExecNotificationQueryAsync(
            wql, query, WBEM_FLAG_SEND_STATUS, nullptr, sink_);
        if (FAILED(hr)) {
            sink_->Release();
            sink_ = nullptr;
            eventWindow_.store(nullptr);
            return false;
        }
        subscribed_ = true;
        return true;
    }

    void Unsubscribe() {
        eventWindow_.store(nullptr);
        if (subscribed_ && services_ && sink_) {
            services_->CancelAsyncCall(sink_);
        }
        if (sink_) {
            sink_->Release();
            sink_ = nullptr;
        }
        subscribed_ = false;
    }

    // L'abonnement est actif et n'a pas signalé d'erreur.
    bool eventHealthy() const {
        return subscribed_ && eventFailed_ == 0;
    }

    bool ready() const { return services_ != nullptr; }

    // Récupère la dernière luminosité reçue par événement (-1 si aucune).
    bool TakeEventBrightness(int& value) {
        const LONG pending = InterlockedExchange(&eventBrightness_, -1);
        if (pending < 0 || pending > 100) {
            return false;
        }
        value = static_cast<int>(pending);
        return true;
    }

    bool Read(int& brightness) {
        brightness = -1;
        IWbemClassObject* obj = nullptr;
        if (!QueryFirstInstance(
                L"SELECT CurrentBrightness FROM WmiMonitorBrightness", &obj)) {
            return false;
        }
        bool ok = false;
        VARIANT var;
        VariantInit(&var);
        if (SUCCEEDED(obj->Get(L"CurrentBrightness", 0, &var, nullptr,
                               nullptr))) {
            VARIANT out;
            VariantInit(&out);
            if (SUCCEEDED(VariantChangeType(&out, &var, 0, VT_I4))) {
                const long value = out.lVal;
                if (value >= 0 && value <= 100) {
                    brightness = static_cast<int>(value);
                    ok = true;
                }
            }
            VariantClear(&out);
        }
        VariantClear(&var);
        obj->Release();
        return ok;
    }

    bool Write(int brightness) {
        if (brightness < 0 || brightness > 100) {
            return false;
        }
        IWbemClassObject* obj = nullptr;
        if (!QueryFirstInstance(
                L"SELECT * FROM WmiMonitorBrightnessMethods", &obj)) {
            return false;
        }
        std::wstring path;
        VARIANT var;
        VariantInit(&var);
        if (SUCCEEDED(obj->Get(L"__PATH", 0, &var, nullptr, nullptr)) &&
            var.vt == VT_BSTR && var.bstrVal) {
            path = var.bstrVal;
        }
        VariantClear(&var);
        obj->Release();
        if (path.empty()) {
            return false;
        }

        IWbemClassObject* cls = nullptr;
        Bstr className(L"WmiMonitorBrightnessMethods");
        HRESULT hr =
            services_->GetObjectW(className, 0, nullptr, &cls, nullptr);
        if (FAILED(hr) || !cls) {
            return false;
        }
        IWbemClassObject* inSig = nullptr;
        IWbemClassObject* outSig = nullptr;
        hr = cls->GetMethod(L"WmiSetBrightness", 0, &inSig, &outSig);
        cls->Release();
        if (outSig) {
            outSig->Release();
        }
        if (FAILED(hr) || !inSig) {
            return false;
        }
        IWbemClassObject* inInst = nullptr;
        hr = inSig->SpawnInstance(0, &inInst);
        inSig->Release();
        if (FAILED(hr) || !inInst) {
            return false;
        }

        VARIANT v;
        VariantInit(&v);
        v.vt = VT_I4;
        v.lVal = 1;  // Timeout (secondes)
        inInst->Put(L"Timeout", 0, &v, 0);
        VariantClear(&v);
        v.vt = VT_UI1;
        v.bVal = static_cast<BYTE>(brightness);
        hr = inInst->Put(L"Brightness", 0, &v, 0);
        if (FAILED(hr)) {
            VariantClear(&v);
            v.vt = VT_I4;
            v.lVal = brightness;
            hr = inInst->Put(L"Brightness", 0, &v, 0);
        }
        VariantClear(&v);

        bool ok = false;
        if (SUCCEEDED(hr)) {
            Bstr method(L"WmiSetBrightness");
            Bstr objectPath(path.c_str());
            hr = services_->ExecMethod(objectPath, method, 0, nullptr, inInst,
                                       nullptr, nullptr);
            ok = SUCCEEDED(hr);
        }
        inInst->Release();
        return ok;
    }

private:
    class Sink : public IWbemObjectSink {
    public:
        explicit Sink(ScreenBrightness* owner) : owner_(owner) {}

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid,
                                                 void** ppv) override {
            if (!ppv) {
                return E_POINTER;
            }
            if (riid == IID_IUnknown || riid == IID_IWbemObjectSink) {
                *ppv = static_cast<IWbemObjectSink*>(this);
                AddRef();
                return S_OK;
            }
            *ppv = nullptr;
            return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef() override {
            return static_cast<ULONG>(InterlockedIncrement(&refCount_));
        }
        ULONG STDMETHODCALLTYPE Release() override {
            const LONG count = InterlockedDecrement(&refCount_);
            if (count == 0) {
                delete this;
            }
            return static_cast<ULONG>(count);
        }
        HRESULT STDMETHODCALLTYPE Indicate(
            LONG objectCount, IWbemClassObject** objects) override {
            if (!objects) {
                return WBEM_S_NO_ERROR;
            }
            for (LONG i = 0; i < objectCount; ++i) {
                IWbemClassObject* eventObject = objects[i];
                if (!eventObject) {
                    continue;
                }
                VARIANT target;
                VariantInit(&target);
                if (SUCCEEDED(eventObject->Get(L"TargetInstance", 0, &target,
                                               nullptr, nullptr)) &&
                    target.vt == VT_UNKNOWN && target.punkVal) {
                    IWbemClassObject* instance = nullptr;
                    if (SUCCEEDED(target.punkVal->QueryInterface(
                            IID_IWbemClassObject,
                            reinterpret_cast<void**>(&instance)))) {
                        VARIANT brightness;
                        VariantInit(&brightness);
                        if (SUCCEEDED(instance->Get(
                                L"CurrentBrightness", 0, &brightness, nullptr,
                                nullptr))) {
                            VARIANT out;
                            VariantInit(&out);
                            if (SUCCEEDED(VariantChangeType(
                                    &out, &brightness, 0, VT_I4))) {
                                const long value = out.lVal;
                                if (value >= 0 && value <= 100) {
                                    owner_->OnEvent(static_cast<int>(value));
                                }
                            }
                            VariantClear(&out);
                        }
                        VariantClear(&brightness);
                        instance->Release();
                    }
                }
                VariantClear(&target);
            }
            return WBEM_S_NO_ERROR;
        }
        HRESULT STDMETHODCALLTYPE SetStatus(LONG flags, HRESULT result,
                                            BSTR, IWbemClassObject*) override {
            if ((flags & WBEM_STATUS_COMPLETE) != 0 && FAILED(result)) {
                InterlockedExchange(&owner_->eventFailed_, 1);
            }
            return WBEM_S_NO_ERROR;
        }

    private:
        LONG refCount_ = 1;
        ScreenBrightness* owner_;
    };

    bool QueryFirstInstance(const wchar_t* queryText,
                            IWbemClassObject** outObj) {
        *outObj = nullptr;
        if (!services_) {
            return false;
        }
        IEnumWbemClassObject* enumerator = nullptr;
        Bstr wql(L"WQL");
        Bstr query(queryText);
        HRESULT hr = services_->ExecQuery(
            wql, query,
            WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr,
            &enumerator);
        if (FAILED(hr) || !enumerator) {
            return false;
        }
        ULONG returned = 0;
        hr = enumerator->Next(3000, 1, outObj, &returned);
        enumerator->Release();
        if (FAILED(hr) || returned != 1 || !*outObj) {
            if (*outObj) {
                (*outObj)->Release();
                *outObj = nullptr;
            }
            return false;
        }
        return true;
    }

    void OnEvent(int value) {
        const HWND window = eventWindow_.load();
        if (!window) {
            return;
        }
        InterlockedExchange(&eventBrightness_, value);
        PostMessageW(window, kMsgBrightnessChanged, 0, 0);
    }

    IWbemServices* services_ = nullptr;
    Sink* sink_ = nullptr;
    bool subscribed_ = false;
    std::atomic<HWND> eventWindow_{nullptr};
    volatile LONG eventBrightness_ = -1;
    volatile LONG eventFailed_ = 0;
};

ScreenBrightness g_wmi;

std::wstring BuildDiagnosticText() {
    std::wstring text;
    if (g_wmi.eventHealthy()) {
        text += T(L"WMI événements", L"WMI events");
    } else if (g_wmi.ready()) {
        text += T(L"WMI repli 1 s", L"WMI 1 s fallback");
    } else {
        text += T(L"WMI indisponible", L"WMI unavailable");
    }
    text += L" · EnergyDrv ";
    text += g.engine.kbdAvailable ? L"OK" : T(L"indisponible", L"unavailable");
    text += T(L" · Erreur : ", L" · Error: ");
    text += DiagErrorLabel(g_lastError);
    return text;
}

// ---------------------------------------------------------------------------
// Rétroéclairage clavier (Lenovo EnergyDrv)
// ---------------------------------------------------------------------------
bool EnergyIoctl(uint32_t function, uint32_t& result) {
    HANDLE handle =
        CreateFileW(kEnergyDevice, GENERIC_READ,
                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return false;
    }
    uint32_t in = function;
    uint32_t out = 0;
    DWORD returned = 0;
    const BOOL ok = DeviceIoControl(handle, kIoctlBacklight, &in, sizeof(in),
                                    &out, sizeof(out), &returned, nullptr);
    CloseHandle(handle);
    if (!ok || returned != sizeof(out)) {
        return false;
    }
    result = out;
    return true;
}

bool ProbeKeyboard(uint32_t& capability) {
    capability = 0;
    uint32_t value = 0;
    if (!EnergyIoctl(kFnCapability, value)) {
        return false;
    }
    capability = value;
    return (value & 1) != 0;
}

bool ReadKeyboardLevel(int& level) {
    uint32_t raw = 0;
    if (!EnergyIoctl(kFnStatus, raw) || (raw & 1) == 0) {
        return false;
    }
    const uint32_t status = raw >> 1;
    if ((status & kKbdStatusEnabled) == 0) {
        return false;
    }
    const uint32_t current = status & 0x7FFF;
    if (current > 2) {
        return false;
    }
    level = static_cast<int>(current);
    return true;
}

bool SetKeyboardLevel(int level) {
    if (level < 0 || level > 2) {
        return false;
    }
    uint32_t ignored = 0;
    return EnergyIoctl(kKbdLevelValue[level], ignored);
}

// ---------------------------------------------------------------------------
// Capot / écran interne (GUID_LIDSWITCH_STATE_CHANGE)
// ---------------------------------------------------------------------------
constexpr wchar_t kLidProbeClass[] = L"KeyBacklightSyncLidProbeWindow";

LRESULT CALLBACK LidProbeProc(HWND hwnd, UINT msg, WPARAM wParam,
                              LPARAM lParam) {
    if (msg == WM_POWERBROADCAST && wParam == PBT_POWERSETTINGCHANGE &&
        lParam) {
        const auto* setting =
            reinterpret_cast<const POWERBROADCAST_SETTING*>(lParam);
        if (setting->DataLength >= sizeof(DWORD) &&
            IsEqualGUID(setting->PowerSetting, GUID_LIDSWITCH_STATE_CHANGE)) {
            DWORD state = 0;
            memcpy(&state, setting->Data, sizeof(state));
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, state != 0 ? 1 : 2);
        }
        return TRUE;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// Interroge l'état courant du capot via une fenêtre sonde temporaire :
// Windows envoie immédiatement l'état courant à l'enregistrement.
// Retourne false si le capot est fermé ; true s'il est ouvert ou inconnu
// (known=false dans ce dernier cas).
bool QueryLidState(bool& known) {
    known = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = LidProbeProc;
        wc.hInstance = inst;
        wc.lpszClassName = kLidProbeClass;
        if (!RegisterClassExW(&wc) &&
            GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            return true;
        }
        classRegistered = true;
    }
    HWND hwnd = CreateWindowExW(0, kLidProbeClass, L"", WS_POPUP, 0, 0, 0, 0,
                                nullptr, nullptr, inst, nullptr);
    if (!hwnd) {
        return true;
    }
    HPOWERNOTIFY notify = RegisterPowerSettingNotification(
        hwnd, &GUID_LIDSWITCH_STATE_CHANGE, DEVICE_NOTIFY_WINDOW_HANDLE);
    if (!notify) {
        DestroyWindow(hwnd);
        return true;
    }
    bool open = true;
    const ULONGLONG start = GetTickCount64();
    MSG msg;
    while (GetTickCount64() - start < 200) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                PostQuitMessage(static_cast<int>(msg.wParam));
                UnregisterPowerSettingNotification(notify);
                DestroyWindow(hwnd);
                return true;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        const LONG_PTR state = GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        if (state == 1 || state == 2) {
            known = true;
            open = state == 1;
            break;
        }
        Sleep(5);
    }
    UnregisterPowerSettingNotification(notify);
    DestroyWindow(hwnd);
    return open;
}

// ---------------------------------------------------------------------------
// Moteur : niveau désiré, application, minuteur d'inactivité
// ---------------------------------------------------------------------------
int DesiredLevel() {
    if (g.cfg.syncEnabled && g.engine.screenValid) {
        return MapLevel(g.cfg, g.engine.screenBrightness);
    }
    return g.cfg.manualLevel;
}

void ApplyKbdLevel(bool force) {
    if (!g.engine.kbdAvailable || !g.engine.lidKnown || !g.engine.lidOpen) {
        return;
    }
    const int desired = DesiredLevel();
    if (!force && g.engine.appliedLevel == desired) {
        return;
    }
    if (SetKeyboardLevel(desired)) {
        g.engine.appliedLevel = desired;
    }
}

// Minuteur unique à échéance dynamique : ne réveille le thread que pour la
// prochaine action utile (fin du délai d'inactivité, contrôle du thème,
// resynchronisation WMI), au lieu d'un tick périodique.
void ScheduleNextTimer() {
    if (!g.window) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    ULONGLONG next = g.lastThemeCheckMs + kThemeCheckMs;
    const ULONGLONG pollInterval =
        g_wmi.eventHealthy() ? kScreenResyncMs : kScreenPollMs;
    const ULONGLONG pollAt = g.engine.lastScreenPollMs + pollInterval;
    if (pollAt < next) {
        next = pollAt;
    }
    if (g.cfg.timerEnabled && g.engine.kbdAvailable && g.engine.lidKnown &&
        g.engine.lidOpen && !g.engine.idleOff && DesiredLevel() > 0 &&
        g.keyboardHook) {
        const ULONGLONG deadline =
            g.engine.lastActivityMs +
            static_cast<ULONGLONG>(g.cfg.timerSeconds) * 1000;
        if (deadline < next) {
            next = deadline;
        }
    }
    if (!g.lidNotify || !g.engine.lidKnown) {
        const ULONGLONG lidAt = g.lastLidPollMs + kLidPollMs;
        if (lidAt < next) {
            next = lidAt;
        }
    }
    // Réessaie rapidement l'installation des hooks en cas d'échec.
    const bool hookMissing =
        g.cfg.timerEnabled && g.engine.lidKnown && g.engine.lidOpen &&
        (!g.keyboardHook || (g.cfg.mouseActivity && !g.rawMouseRegistered));
    if (hookMissing) {
        const ULONGLONG retryAt = now + 5000;
        if (retryAt < next) {
            next = retryAt;
        }
    }
    ULONGLONG delay = next > now ? next - now : 0;
    if (delay < 20) {
        delay = 20;  // marge anti-boucle (0 = timer infini pour SetTimer)
    } else if (delay > 60000) {
        delay = 60000;
    }
    SetTimer(g.window, kTimerId, static_cast<UINT>(delay), nullptr);
}

// L'utilisateur vient de modifier un réglage : on applique tout de suite et on
// annule l'extinction du minuteur (le clavier se rallume).
void ApplyUserChange() {
    g.engine.idleOff = false;
    g.engine.lastActivityMs = GetTickCount64();
    ApplyKbdLevel(true);
    ScheduleNextTimer();
}

void EngineTick(ULONGLONG now) {
    if (!g.engine.kbdAvailable || !g.engine.lidKnown || !g.engine.lidOpen) {
        return;
    }
    const int desired = DesiredLevel();
    if (!g.cfg.timerEnabled) {
        g.engine.idleOff = false;
        ApplyKbdLevel(false);
        return;
    }
    // Sans hook clavier, une extinction par minuteur serait impossible à
    // annuler par la frappe : on laisse le clavier allumé et on réessaie
    // l'installation du hook à chaque tick (UpdateHooks dans OnTimer).
    if (!g.keyboardHook) {
        g.engine.idleOff = false;
        ApplyKbdLevel(false);
        return;
    }
    const ULONGLONG delayMs =
        static_cast<ULONGLONG>(g.cfg.timerSeconds) * 1000;
    if (!g.engine.idleOff) {
        if (desired == 0) {
            ApplyKbdLevel(false);
        } else if (now - g.engine.lastActivityMs >= delayMs) {
            if (SetKeyboardLevel(0)) {
                g.engine.appliedLevel = 0;
            }
            g.engine.idleOff = true;
            g.engine.idleSinceMs = now;
        } else {
            ApplyKbdLevel(false);
        }
    } else if (g.engine.lastActivityMs > g.engine.idleSinceMs) {
        g.engine.idleOff = false;
        if (SetKeyboardLevel(desired)) {
            g.engine.appliedLevel = desired;
        }
    } else if (desired == 0) {
        g.engine.idleOff = false;
    }
}

// Met à jour la luminosité écran connue et applique le suivi si elle change.
void UpdateScreenBrightness(int value) {
    if (value < 0 || value > 100) {
        return;
    }
    if (g.engine.screenValid && g.engine.screenBrightness == value) {
        return;
    }
    g.engine.screenValid = true;
    g.engine.screenBrightness = value;
    EngineTick(GetTickCount64());
    Refresh();
    ScheduleNextTimer();
}

LRESULT CALLBACK LowLevelKeyboardProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
        g.engine.lastActivityMs = GetTickCount64();
        if (g.engine.idleOff) {
            PostMessageW(g.window, kMsgActivity, 0, 0);
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

// Souris : entrée brute (WM_INPUT) plutôt qu'un hook global WH_MOUSE_LL, pour
// ne pas s'insérer dans la chaîne d'entrée de la session. Enregistrée
// uniquement quand le minuteur et l'option souris sont actifs.
bool RegisterMouseRawInput(bool enable) {
    RAWINPUTDEVICE device{};
    device.usUsagePage = 0x01;
    device.usUsage = 0x02;  // souris
    device.dwFlags = enable ? RIDEV_INPUTSINK : RIDEV_REMOVE;
    device.hwndTarget = enable ? g.window : nullptr;
    return RegisterRawInputDevices(&device, 1, sizeof(device)) != FALSE;
}

// N'installe clavier/souris que lorsque le minuteur en a besoin.
void UpdateHooks() {
    if (!g.window) {
        return;
    }
    // Gestion inactive quand l'écran interne est fermé ou d'état inconnu :
    // aucun hook ni entrée brute souris pendant ce temps.
    const bool lidActive = g.engine.lidKnown && g.engine.lidOpen;
    const bool wantKeyboard = g.cfg.timerEnabled && lidActive;
    const bool wantMouse =
        g.cfg.timerEnabled && g.cfg.mouseActivity && lidActive;
    if (wantKeyboard && !g.keyboardHook) {
        g.keyboardHook = SetWindowsHookExW(
            WH_KEYBOARD_LL, LowLevelKeyboardProc,
            reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(g.window, GWLP_HINSTANCE)),
            0);
        if (g.keyboardHook) {
            ClearDiagError(DiagError::KeyboardHook);
        } else {
            SetDiagError(DiagError::KeyboardHook);
        }
    } else if (!wantKeyboard && g.keyboardHook) {
        UnhookWindowsHookEx(g.keyboardHook);
        g.keyboardHook = nullptr;
    }
    if (wantMouse != g.rawMouseRegistered) {
        if (RegisterMouseRawInput(wantMouse)) {
            g.rawMouseRegistered = wantMouse;
        }
    }
}

// Ouverture/fermeture du capot (écran interne) : la gestion du rétroéclairage
// du clavier n'est active que capot ouvert.
void OnLidStateChanged(bool open) {
    const bool changed = (g.engine.lidOpen != open) || !g.engine.lidKnown;
    g.engine.lidOpen = open;
    g.engine.lidKnown = true;
    g.engine.idleOff = false;
    if (open && changed) {
        g.engine.lastActivityMs = GetTickCount64();
        ApplyKbdLevel(true);
    }
    UpdateHooks();
    Refresh();
    ScheduleNextTimer();
}

// ---------------------------------------------------------------------------
// DPI, fenêtre, démarrage automatique
// ---------------------------------------------------------------------------
int MonitorDpi(HMONITOR monitor) {
    using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
    static GetDpiForMonitorFn getDpi = []() {
        HMODULE shcore = LoadLibraryW(L"shcore.dll");
        return shcore ? reinterpret_cast<GetDpiForMonitorFn>(
                            GetProcAddress(shcore, "GetDpiForMonitor"))
                      : nullptr;
    }();
    UINT dx = 0, dy = 0;
    if (getDpi && monitor &&
        SUCCEEDED(getDpi(monitor, 0 /* MDT_EFFECTIVE_DPI */, &dx, &dy)) &&
        dx > 0) {
        return static_cast<int>(dx);
    }
    return 96;
}

bool MonitorWorkArea(HMONITOR monitor, RECT& work) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (monitor && GetMonitorInfoW(monitor, &info)) {
        work = info.rcWork;
        return true;
    }
    return false;
}

std::wstring ModuleDir() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return L"";
    }
    std::wstring s(path, n);
    size_t slash = s.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"" : s.substr(0, slash + 1);
}

std::wstring ModulePath(const wchar_t* name) {
    return ModuleDir() + name;
}

bool RunEntryExists() {
    DWORD type = 0;
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ,
                     &type, nullptr, &size) != ERROR_SUCCESS ||
        size < sizeof(wchar_t)) {
        return false;
    }
    std::wstring value(size / sizeof(wchar_t), L'\0');
    DWORD cb = size;
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ,
                     &type, value.data(), &cb) != ERROR_SUCCESS) {
        return false;
    }
    value.resize(wcsnlen(value.c_str(), value.size()));
    const std::wstring expected =
        L"\"" + ModulePath(L"KeyBacklightSync.exe") + L"\" --tray";
    return _wcsicmp(value.c_str(), expected.c_str()) == 0;
}

bool SetAutostart(bool enable) {
    if (!enable) {
        LONG res = RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, kRunValue);
        return res == ERROR_SUCCESS || res == ERROR_FILE_NOT_FOUND;
    }
    std::wstring cmd =
        L"\"" + ModulePath(L"KeyBacklightSync.exe") + L"\" --tray";
    return RegSetKeyValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, REG_SZ,
                           cmd.c_str(),
                           static_cast<DWORD>((cmd.size() + 1) *
                                              sizeof(wchar_t))) ==
           ERROR_SUCCESS;
}

void ShowError(const wchar_t* text) {
    MessageBoxW(g.window, text, L"KeyBacklight Sync", MB_ICONWARNING);
}

// Écrit un ou plusieurs réglages dans HKCU sous verrou inter-processus. En cas
// d'échec, prévient et recharge la configuration réellement enregistrée.
bool PersistFields(
    std::initializer_list<std::pair<const wchar_t*, DWORD>> fields) {
    ConfigLock lock;
    bool ok = lock.acquired();
    if (ok) {
        std::vector<DWORD> oldValues;
        oldValues.reserve(fields.size());
        for (const auto& field : fields) {
            oldValues.push_back(ReadDword(field.first, 0));
        }
        size_t written = 0;
        for (const auto& field : fields) {
            if (!WriteDword(field.first, field.second)) {
                ok = false;
                break;
            }
            ++written;
        }
        if (!ok) {
            size_t index = 0;
            for (const auto& field : fields) {
                if (index >= written) {
                    break;
                }
                WriteDword(field.first, oldValues[index]);
                ++index;
            }
        }
    }
    if (ok) {
        ClearDiagError(DiagError::ConfigWrite);
        return true;
    }
    SetDiagError(DiagError::ConfigWrite);
    ShowError(T(L"Impossible d'enregistrer la configuration.",
                L"Cannot save configuration."));
    g.cfg = LoadConfig();
    g.cfg.autostartWanted = RunEntryExists();
    return false;
}

bool PersistField(const wchar_t* name, DWORD value) {
    return PersistFields({{name, value}});
}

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
struct LayoutRects {
    RECT cardSync{};
    RECT cardTimer{};
    RECT cardManual{};
    RECT cardAutostart{};
    RECT cardTheme{};
    RECT cardLang{};
    RECT cardParams{};
    RECT cardState{};
    RECT cardDiag{};
    RECT cardReset{};
    RECT cardAbout{};
    RECT control[kIdMax]{};
};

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
    int y = margin - g.scrollY;
    auto placeCard = [&](RECT& r, int h) {
        r = {margin, y, margin + cardW, y + h};
        y = r.bottom + gap;
    };
    placeCard(l.cardSync, Px(220));
    placeCard(l.cardTimer, Px(150));
    placeCard(l.cardManual, Px(72));
    placeCard(l.cardAutostart, Px(72));
    placeCard(l.cardTheme, Px(62));
    placeCard(l.cardLang, Px(62));
    placeCard(l.cardParams, Px(72));
    placeCard(l.cardState, Px(100));
    placeCard(l.cardDiag, Px(62));
    placeCard(l.cardReset, Px(62));
    placeCard(l.cardAbout, Px(72));

    const int switchW = Px(48);
    const int switchH = Px(32);
    auto placeSwitch = [&](const RECT& card, int id) {
        l.control[id] = {card.right - Px(10) - switchW, card.top + Px(20),
                         card.right - Px(10), card.top + Px(20) + switchH};
    };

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
            l.control[kIdMapBase + row * 3 + level] = {x, segY, x + segW,
                                                       segY + segH};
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

    // Carte « Thème ».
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

    // Carte « Langue ».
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
        DrawCard(graphics, L.cardSync);
        DrawCard(graphics, L.cardTimer);
        DrawCard(graphics, L.cardManual);
        DrawCard(graphics, L.cardAutostart);
        DrawCard(graphics, L.cardTheme);
        DrawCard(graphics, L.cardLang);
        DrawCard(graphics, L.cardParams);
        DrawCard(graphics, L.cardState);
        DrawCard(graphics, L.cardDiag);
        DrawCard(graphics, L.cardReset);
        DrawCard(graphics, L.cardAbout);
    }

    const UINT leftEllipsis =
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS;
    const UINT centered =
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;

    // ---- Carte Suivi écran → clavier ----
    const int syncL = L.cardSync.left + Px(10);
    const int syncTitleRight = L.control[kIdSync].left - Px(8);
    RECT r = {syncL, L.cardSync.top + Px(10), syncTitleRight,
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
        if (w <= 0 || h <= 0) {
            continue;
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
    return Px(kContentHeight);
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

// ---------------------------------------------------------------------------
// Commandes
// ---------------------------------------------------------------------------
void OnExportClicked() {
    wchar_t path[MAX_PATH] = L"KeyBacklightSync.ini";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g.window;
    ofn.lpstrFilter = T(
        L"Paramètres KeyBacklight Sync (*.ini)\0*.ini\0Tous les fichiers (*.*)\0*.*\0",
        L"KeyBacklight Sync settings (*.ini)\0*.ini\0All files (*.*)\0*.*\0");
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"ini";
    ofn.lpstrTitle = T(L"Exporter les paramètres", L"Export settings");
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER |
                OFN_NOCHANGEDIR;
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

struct ImportDialogContext {
    ImportPreview preview;
    std::wstring path;
    bool accepted = false;
    int rowKey[kSetCount] = {};
    int rowCount = 0;
    bool rowChecked[kSetCount] = {};
    HWND checks[kSetCount] = {};
    HWND toggle = nullptr;
    bool allChecked = true;
    bool warning = false;
    RECT checkRects[kSetCount] = {};
    RECT toggleRect{};
    RECT okRect{};
    RECT cancelRect{};
    int infoY = 0;
    int fileY = 0;
    int rowsTop = 0;
    int warningY = 0;
    int buttonsY = 0;
    int buttonsH = 0;
};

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
            HWND ctl = CreateWindowExW(
                0, L"BUTTON", name.c_str(),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, rc.left,
                rc.top, rc.right - rc.left, rc.bottom - rc.top, hwnd,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(IDC_IMPORT_ROW_BASE + r)),
                inst, nullptr);
            if (ctl) {
                SetWindowSubclass(ctl, ButtonSubclassProc, 1, 0);
            }
            ctx->checks[r] = ctl;
        }
        auto makeButton = [&](int id, const wchar_t* text,
                              const RECT& rc) -> HWND {
            HWND button = CreateWindowExW(
                0, L"BUTTON", text,
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, rc.left,
                rc.top, rc.right - rc.left, rc.bottom - rc.top, hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst,
                nullptr);
            if (button) {
                SetWindowSubclass(button, ButtonSubclassProc, 1, 0);
            }
            return button;
        };
        ctx->toggle = makeButton(
            IDC_IMPORT_TOGGLE, T(L"Tout décocher", L"Deselect all"),
            ctx->toggleRect);
        makeButton(IDOK, T(L"Importer la sélection", L"Import selected"),
                   ctx->okRect);
        makeButton(IDCANCEL, T(L"Annuler", L"Cancel"), ctx->cancelRect);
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

struct ThemedMessageContext {
    std::wstring message;
    std::wstring updateResult;
    bool error = false;
    bool showProjectLink = false;
    bool showUpdateCheck = false;
    RECT okRect{};
    RECT linkRect{};
    RECT updateRect{};
};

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
        auto makeButton = [&](int id, const wchar_t* text,
                              const RECT& rc) -> HWND {
            HWND button = CreateWindowExW(
                0, L"BUTTON", text,
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, rc.left,
                rc.top, rc.right - rc.left, rc.bottom - rc.top, hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                cs->hInstance, nullptr);
            if (button) {
                SetWindowSubclass(button, ButtonSubclassProc, 1, 0);
            }
            return button;
        };
        makeButton(IDOK, L"OK", ctx->okRect);
        if (ctx->showProjectLink) {
            makeButton(IDC_OPEN_PROJECT,
                       T(L"Page du projet", L"Project page"),
                       ctx->linkRect);
        }
        if (ctx->showUpdateCheck) {
            makeButton(IDC_CHECK_UPDATE,
                       T(L"Vérifier les mises à jour",
                         L"Check for updates"),
                       ctx->updateRect);
        }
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
        if (item->CtlID == IDC_OPEN_PROJECT) {
            DrawDialogButton(item->hDC, item->rcItem,
                             T(L"Page du projet", L"Project page"), false,
                             focus);
            return TRUE;
        }
        if (item->CtlID == IDC_CHECK_UPDATE) {
            DrawDialogButton(item->hDC, item->rcItem,
                             T(L"Vérifier les mises à jour",
                               L"Check for updates"),
                             false, focus);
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
        } else if (id == IDC_OPEN_PROJECT) {
            ShellExecuteW(nullptr, L"open",
                          L"https://github.com/JC-LGMS/KeyBacklightSync",
                          nullptr, nullptr, SW_SHOWNORMAL);
        } else if (id == IDC_CHECK_UPDATE) {
            HCURSOR oldCursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
            std::wstring latest;
            std::wstring updateError;
            const bool ok = CheckForUpdate(latest, updateError);
            SetCursor(oldCursor);
            if (!ok) {
                ctx->updateResult =
                    T(L"Impossible de vérifier les mises à jour : ",
                      L"Cannot check for updates: ") +
                    updateError;
            } else if (IsNewerVersion(latest, kAppVersion)) {
                ctx->updateResult =
                    std::wstring(T(L"Nouvelle version disponible : ",
                                   L"Update available: ")) +
                    latest + T(L" (actuelle : ", L" (current: ") +
                    kAppVersion + L")";
            } else {
                ctx->updateResult =
                    std::wstring(T(L"Vous utilisez déjà la dernière version (",
                                   L"You are already using the latest version (")) +
                    kAppVersion + L").";
            }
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

using AdjustWindowRectExForDpiFn = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD,
                                                 UINT);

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
                       const wchar_t* title, bool showProjectLink,
                       bool showUpdateCheck) {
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
    const int actionW = Px(176);
    const int buttonH = Px(30);
    const int buttonGap = Px(8);
    const int buttonY = margin + textH + Px(16);
    const int clientH = buttonY + buttonH + margin;
    ThemedMessageContext ctx;
    ctx.message = message;
    ctx.error = error;
    ctx.showProjectLink = showProjectLink;
    ctx.showUpdateCheck = showUpdateCheck;
    ctx.okRect = {clientW - margin - buttonW, buttonY, clientW - margin,
                  buttonY + buttonH};
    int actionRight = ctx.okRect.left - buttonGap;
    if (showProjectLink) {
        ctx.linkRect = {actionRight - actionW, buttonY, actionRight,
                        buttonY + buttonH};
        actionRight = ctx.linkRect.left - buttonGap;
    }
    if (showUpdateCheck) {
        ctx.updateRect = {actionRight - actionW, buttonY, actionRight,
                          buttonY + buttonH};
    }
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
    if (!ctx.updateResult.empty()) {
        ShowThemedMessage(owner, ctx.updateResult, false,
                          T(L"Mise à jour", L"Update"));
    }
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
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g.window;
    ofn.lpstrFilter = T(
        L"Paramètres KeyBacklight Sync (*.ini)\0*.ini\0Tous les fichiers (*.*)\0*.*\0",
        L"KeyBacklight Sync settings (*.ini)\0*.ini\0All files (*.*)\0*.*\0");
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"ini";
    ofn.lpstrTitle = T(L"Importer les paramètres", L"Import settings");
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER |
                OFN_NOCHANGEDIR;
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
    wchar_t message[600];
    _snwprintf_s(message, _TRUNCATE,
                 T(L"%d paramètre(s) importé(s) depuis :\n%ls",
                   L"%d setting(s) imported from:\n%ls"),
                 count, path);
    ReloadFromRegistry();
    ShowThemedMessage(g.window, message, false);
}

void OnCommand(int id, int code) {
    if (code != BN_CLICKED) {
        return;
    }
    if (id == kIdSync) {
        g.cfg.syncEnabled = !g.cfg.syncEnabled;
        if (PersistField(L"SyncEnabled", g.cfg.syncEnabled ? 1 : 0)) {
            ApplyUserChange();
        }
    } else if (id == kIdTimer) {
        g.cfg.timerEnabled = !g.cfg.timerEnabled;
        if (PersistField(L"TimerEnabled", g.cfg.timerEnabled ? 1 : 0)) {
            g.engine.idleOff = false;
            UpdateHooks();
            ApplyUserChange();
        } else {
            UpdateHooks();
        }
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
        ShowThemedMessage(g.window, BuildAboutText(), false,
                          T(L"À propos de KeyBacklight Sync",
                            L"About KeyBacklight Sync"),
                          true, true);
    }
    Refresh();
    ScheduleNextTimer();
}

// Recharge la configuration écrite dans HKCU (par la CLI ou un autre outil)
// et l'applique à chaud, sans redémarrer l'instance résidente.
void ReloadFromRegistry() {
    const Config old = g.cfg;
    g.cfg = LoadConfig();
    g.cfg.autostartWanted = RunEntryExists();
    g_lastError = LoadDiagError();
    LoadLanguageFromRegistry();
    const int oldTheme = g.themeMode;
    g.themeMode =
        ClampInt(static_cast<int>(ReadDword(L"GuiTheme", oldTheme)), 0, 2);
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
        g_wmi.Unsubscribe();
        if (g_wmi.Init()) {
            g_wmi.Subscribe(g.window);
        }
    }
    if (now >= g.lastThemeCheckMs + kThemeCheckMs) {
        g.lastThemeCheckMs = now;
        RefreshTheme();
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

// Sélectionne des clés d'import par nom (--only) ou par numéro (interactif).
bool SelectImportKeys(const std::wstring& list, bool byNumber,
                      const int keys[], int presentCount,
                      bool selected[kSetCount], std::wstring& error) {
    std::wstring token;
    auto applyToken = [&](const std::wstring& name) -> bool {
        if (name.empty()) {
            return true;
        }
        if (byNumber) {
            int number = 0;
            if (!ParseIntText(name.c_str(), number) || number < 1 ||
                number > presentCount) {
                error = T(L"Numéro invalide : ", L"Invalid number: ") + name;
                return false;
            }
            selected[keys[number - 1]] = true;
            return true;
        }
        for (int i = 0; i < presentCount; ++i) {
            if (_wcsicmp(name.c_str(), kSettingKeyNames[keys[i]]) == 0) {
                selected[keys[i]] = true;
                return true;
            }
        }
        for (int i = 0; i < kSetCount; ++i) {
            if (_wcsicmp(name.c_str(), kSettingKeyNames[i]) == 0) {
                error = T(L"Clé absente du fichier : ",
                          L"Key not present in file: ") +
                        name;
                return false;
            }
        }
        error = T(L"Clé inconnue pour --only : ",
                  L"Unknown key for --only: ") +
                name;
        return false;
    };
    for (wchar_t ch : list) {
        if (ch == L',' || ch == L';' || ch == L' ' || ch == L'\t') {
            if (!applyToken(token)) {
                return false;
            }
            token.clear();
        } else {
            token += ch;
        }
    }
    return applyToken(token);
}

// ---------------------------------------------------------------------------
// Auto-contrôle (--selfcheck) : logique de mapping + sonde matérielle lecture seule
// ---------------------------------------------------------------------------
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
                  !IsNewerVersion(L"1.0.2", L"1.0.3"),
              T(L"comparaison de versions sémantique",
                L"semantic version comparison"));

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

#ifdef KEYBACKLIGHTSYNC_CLI
// ---------------------------------------------------------------------------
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

void CliPrint(const wchar_t* format, ...) {
    wchar_t buffer[1024];
    va_list args;
    va_start(args, format);
    _vsnwprintf_s(buffer, _TRUNCATE, format, args);
    va_end(args);
    CliWriteStream(STD_OUTPUT_HANDLE, buffer);
}

void CliError(const wchar_t* format, ...) {
    wchar_t buffer[1024];
    va_list args;
    va_start(args, format);
    _vsnwprintf_s(buffer, _TRUNCATE, format, args);
    va_end(args);
    CliWriteStream(STD_ERROR_HANDLE, buffer);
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
    const Config cfg = LoadConfig();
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
    const int themeMode =
        ClampInt(static_cast<int>(ReadDword(L"GuiTheme", 0)), 0, 2);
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
    if (cmd == L"help" || cmd == L"--help" || cmd == L"-h" || cmd == L"/?") {
        CliPrintUsage(STD_OUTPUT_HANDLE);
        return 0;
    }
    if (cmd == L"version" || cmd == L"--version" || cmd == L"-v") {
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
        std::wstring updateError;
        if (!CheckForUpdate(latest, updateError)) {
            CliError(T(L"Impossible de vérifier les mises à jour : %ls\n",
                       L"Cannot check for updates: %ls\n"),
                     updateError.c_str());
            return 1;
        }
        if (IsNewerVersion(latest, kAppVersion)) {
            CliPrint(T(L"Nouvelle version disponible : %ls (actuelle : %ls)\n",
                       L"Update available: %ls (current: %ls)\n"),
                     latest.c_str(), kAppVersion);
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
        CliWriteConfigAndApply(LoadConfig());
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
    auto saveFailed = []() {
        CliError(T(L"Impossible d'enregistrer la configuration.\n",
                   L"Cannot save configuration.\n"));
        return 1;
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
        {
            ConfigLock lock;
            if (!lock.acquired()) {
                return saveFailed();
            }
            cfg = LoadConfig();
            if (_wcsicmp(argv[1], L"sync") == 0) {
                cfg.syncEnabled = on;
            } else if (_wcsicmp(argv[1], L"mouse") == 0) {
                cfg.mouseActivity = on;
            } else {
                cfg.timerEnabled = on;
            }
            if (!SaveConfig(cfg)) {
                return saveFailed();
            }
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
        {
            ConfigLock lock;
            if (!lock.acquired()) {
                return saveFailed();
            }
            cfg = LoadConfig();
            cfg.timerSeconds = seconds;
            NormalizeConfig(cfg);
            if (!SaveConfig(cfg)) {
                return saveFailed();
            }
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
        {
            ConfigLock lock;
            if (!lock.acquired()) {
                return saveFailed();
            }
            cfg = LoadConfig();
            if (low) {
                cfg.threshLow = percent;
            } else {
                cfg.threshHigh = percent;
            }
            NormalizeConfig(cfg);
            if (low) {
                cfg.threshLow =
                    ClampInt(cfg.threshLow, 0, cfg.threshHigh - kThresholdStep);
            } else {
                cfg.threshHigh =
                    ClampInt(cfg.threshHigh, cfg.threshLow + kThresholdStep, 100);
            }
            if (!SaveConfig(cfg)) {
                return saveFailed();
            }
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
        Config cfg;
        const wchar_t* rangeName = nullptr;
        {
            ConfigLock lock;
            if (!lock.acquired()) {
                return saveFailed();
            }
            cfg = LoadConfig();
            if (_wcsicmp(argv[2], L"low") == 0) {
                cfg.levelLow = level;
                rangeName = T(L"basse", L"low");
            } else if (_wcsicmp(argv[2], L"mid") == 0) {
                cfg.levelMid = level;
                rangeName = T(L"moyenne", L"middle");
            } else {
                cfg.levelHigh = level;
                rangeName = T(L"haute", L"high");
            }
            if (!SaveConfig(cfg)) {
                return saveFailed();
            }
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
        {
            ConfigLock lock;
            if (!lock.acquired()) {
                return saveFailed();
            }
            cfg = LoadConfig();
            cfg.manualLevel = level;
            cfg.syncEnabled = false;
            if (!SaveConfig(cfg)) {
                return saveFailed();
            }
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
                Config cfg = LoadConfig();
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
        const Config cfg = LoadConfig();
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
#endif  // KEYBACKLIGHTSYNC_CLI

}  // namespace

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
        for (int attempt = 0; attempt < 40 && !existing; ++attempt) {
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

    g.cfg = LoadConfig();
    g.cfg.autostartWanted = RunEntryExists();
    g_lastError = LoadDiagError();
    g.themeMode = ClampInt(static_cast<int>(ReadDword(L"GuiTheme", 0)), 0, 2);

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
    return CliMain(argc, argv);
}
#endif
