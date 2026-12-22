// SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "KeyBacklightSync.h"

namespace kbs {
int g_langMode = 0;
bool g_english = false;
DiagError g_lastError = DiagError::None;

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
        L"\nRétroéclairage du clavier synchronisé sur la luminosité de l'écran interne.\n"
        L"Licence : GPL-3.0-or-later\n"
        L"Copyright (C) 2026 Jean-Cyril Poiraud <jclgms@gmail.com>\n"
        L"Dépôt : https://github.com/JC-LGMS/KeyBacklightSync\n"
        L"Remerciements : gonwan (ideapad-keyboard-backlight), pilote Linux "
        L"ideapad-laptop (Rong Zhang), Pillow.",
        L"\nKeyboard backlight synchronized with the internal screen brightness.\n"
        L"License: GPL-3.0-or-later\n"
        L"Copyright (C) 2026 Jean-Cyril Poiraud <jclgms@gmail.com>\n"
        L"Repository: https://github.com/JC-LGMS/KeyBacklightSync\n"
        L"Acknowledgements: gonwan (ideapad-keyboard-backlight), Linux "
        L"ideapad-laptop driver (Rong Zhang), Pillow.");
    return text;
}


// ---------------------------------------------------------------------------
// Configuration (HKCU\Software\KeyBacklightSync)
// ---------------------------------------------------------------------------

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

DWORD ReadDword(const wchar_t* name, DWORD defaultValue) {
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
ConfigLock::ConfigLock() {
    handle = CreateMutexW(nullptr, FALSE, L"Local\\KeyBacklightSyncConfig");
    if (handle) {
        const DWORD wait = WaitForSingleObject(handle, 2000);
        owned = (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED);
    }
}

ConfigLock::~ConfigLock() {
    if (handle) {
        if (owned) {
            ReleaseMutex(handle);
        }
        CloseHandle(handle);
    }
}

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
    const bool oldAutostart = RunEntryExists();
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
    if (oldAutostart && !SetAutostart(false)) {
        SaveConfig(oldCfg);
        WriteDword(L"GuiTheme", static_cast<DWORD>(oldTheme));
        WriteDword(L"Language", static_cast<DWORD>(oldLang));
        WriteDword(L"LastError", oldLastError);
        return false;
    }
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kRegSubKey, L"GuiX");
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kRegSubKey, L"GuiY");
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

const wchar_t* const kSettingKeyNames[kSetCount] = {
    L"SyncEnabled",  L"LevelLow",     L"LevelMid",     L"LevelHigh",
    L"ThreshLow",    L"ThreshHigh",   L"TimerEnabled", L"TimerSeconds",
    L"MouseActivity", L"ManualLevel", L"GuiTheme",     L"Language"};

const SettingLabelTable kSettingLabels{};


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

// Instantané compact de l'état affiché, comparé sans allocation à chaque tick.



App g;

int Px(int value) {
    return MulDiv(value, g.dpi, 96);
}

Color GdiColor(COLORREF color, BYTE alpha) {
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

std::wstring FormatUpdateError(UpdateError error, DWORD httpStatus) {
    switch (error) {
    case UpdateError::InvalidArguments:
        return T(L"arguments invalides", L"invalid arguments");
    case UpdateError::Network:
        return T(L"erreur réseau", L"network error");
    case UpdateError::Http:
        return L"HTTP " + std::to_wstring(httpStatus);
    case UpdateError::InvalidResponse:
        return T(L"réponse invalide", L"invalid response");
    default:
        return T(L"erreur inconnue", L"unknown error");
    }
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

void ToggleSyncEnabled() {
    g.cfg.syncEnabled = !g.cfg.syncEnabled;
    if (PersistField(L"SyncEnabled", g.cfg.syncEnabled ? 1 : 0)) {
        ApplyUserChange();
    }
}

void ToggleTimerEnabled() {
    g.cfg.timerEnabled = !g.cfg.timerEnabled;
    if (PersistField(L"TimerEnabled", g.cfg.timerEnabled ? 1 : 0)) {
        g.engine.idleOff = false;
        UpdateHooks();
        ApplyUserChange();
    } else {
        UpdateHooks();
    }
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
    bool ok = false;
    {
        ConfigLock lock;
        ok = lock.acquired();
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
        }
    }
    if (ok) {
        return true;
    }
    SetDiagError(DiagError::ConfigWrite);
    ShowError(T(L"Impossible d'enregistrer la configuration.",
                L"Cannot save configuration."));
    {
        ConfigLock lock;
        g.cfg = LoadConfig();
    }
    g.cfg.autostartWanted = RunEntryExists();
    return false;
}

bool PersistField(const wchar_t* name, DWORD value) {
    return PersistFields({{name, value}});
}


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


}  // namespace kbs
