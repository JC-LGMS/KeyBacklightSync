#pragma once
#include <windows.h>
#include <algorithm>
using std::max;
using std::min;
#include <atomic>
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

namespace kbs {
using namespace Gdiplus;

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
constexpr UINT kMsgUpdateDone = WM_APP + 8;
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
constexpr int kClientHeight = 694;
constexpr int kContentHeightMain = 689;
constexpr int kContentHeightAdvanced = 472;

enum class DiagError : DWORD {
    None = 0,
    ScreenWrite = 1,
    ScreenUnavailable = 2,
    ConfigWrite = 3,
    KeyboardHook = 4,
};
extern DiagError g_lastError;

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
constexpr int kIdPageMain = 135;
constexpr int kIdPageAdvanced = 136;
constexpr int kIdMax = 137;

// Identifiants du menu de la zone de notification.
constexpr UINT kMenuOpen = 1;
constexpr UINT kMenuSync = 2;
constexpr UINT kMenuTimer = 3;
constexpr UINT kMenuExit = 4;
constexpr UINT kMenuAbout = 5;
constexpr UINT kMenuBrightBase = 100;
constexpr UINT kMenuKbdBase = 200;


extern int g_langMode;
extern bool g_english;

inline const wchar_t* T(const wchar_t* fr, const wchar_t* en) {
    return g_english ? en : fr;
}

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
inline const LevelNameTable kLevelNames{false, false};
inline const LevelNameTable kLevelInlineNames{true, false};
inline const LevelNameTable kLevelSegmentNames{false, true};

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

extern const wchar_t* const kSettingKeyNames[kSetCount];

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
extern const SettingLabelTable kSettingLabels;

struct ImportPreview {
    bool present[kSetCount] = {};
    int currentValue[kSetCount] = {};
    int newValue[kSetCount] = {};
};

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
    int mapRowsTop = 0;
    int mapRowH = 0;
    RECT control[kIdMax]{};
};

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

struct UpdateCheckJob {
    std::atomic<int> refs{2};
    std::atomic<HWND> popup{nullptr};
    std::wstring latest;
    std::wstring error;
    bool ok = false;
    void Release() {
        if (refs.fetch_sub(1) == 1) {
            delete this;
        }
    }
};

struct ThemedMessageContext {
    std::wstring message;
    std::wstring updateResult;
    bool error = false;
    bool showProjectLink = false;
    bool showUpdateCheck = false;
    RECT okRect{};
    RECT linkRect{};
    RECT updateRect{};
    UpdateCheckJob* updateJob = nullptr;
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
    int currentPage = 0;
    bool controlRegionClipped[kIdMax] = {};
};

extern App g;
extern ScreenBrightness g_wmi;

using AdjustWindowRectExForDpiFn = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD,
                                                 UINT);

struct ConfigLock {
    HANDLE handle = nullptr;
    bool owned = false;
    ConfigLock();
    ~ConfigLock();
    bool acquired() const { return owned; }
    ConfigLock(const ConfigLock&) = delete;
    ConfigLock& operator=(const ConfigLock&) = delete;
};

// Declarations
const wchar_t* DiagErrorLabel(DiagError error);
void FormatWindowTitle(wchar_t* buffer, size_t count);
std::wstring BuildAboutText();
int ClampInt(int value, int lo, int hi);
int SnapStep(int value, int lo, int hi, int step);
void NormalizeConfig(Config& c);
void AdjustThreshLow(Config& c, int delta);
void AdjustThreshHigh(Config& c, int delta);
void AdjustTimerSeconds(Config& c, int delta);
int MapLevel(const Config& c, int screenBrightness);
DWORD ReadDword(const wchar_t* name, DWORD defaultValue = 0);
bool WriteDword(const wchar_t* name, DWORD value);
DiagError LoadDiagError();
void SetDiagError(DiagError error);
void ClearDiagError(DiagError error);
bool ResolveEnglish(int mode);
void LoadLanguageFromRegistry();
Config LoadConfig();
bool SaveConfig(const Config& c);
bool ResetAllSettings(std::wstring& error);
std::wstring WidenUtf8(const std::string& text);
bool ReadAllTextFile(const std::wstring& path, std::string& out, std::wstring& error);
bool ExportSettingsFile(const std::wstring& path, std::wstring& error);
int SettingValueFromConfig(const Config& cfg, int theme, int lang, int key);
void SetConfigValue(Config& cfg, int& theme, int& lang, int key, int value);
std::wstring FormatSettingValue(int key, int value);
bool ParseImportData(const std::string& data, const Config& currentCfg, int currentTheme, int currentLang, ImportPreview& preview, std::wstring& error);
bool ParseImportFile(const std::wstring& path, ImportPreview& preview, std::wstring& error);
void ApplyImportToConfig(const ImportPreview& preview, const bool selected[kSetCount], Config& cfg, int& theme, int& lang);
bool ApplyImportSelection(const ImportPreview& preview, const bool selected[kSetCount], std::wstring& error);
COLORREF MixColor(COLORREF a, COLORREF b, int percentB);
int Luma(COLORREF c);
bool SystemUsesDarkTheme();
COLORREF SystemAccentColor();
int Px(int value);
Color GdiColor(COLORREF color, BYTE alpha = 255);
void BuildTheme(bool dark, COLORREF accentBase);
bool ComputeTheme();
HRESULT SetDwmAttribute(HWND hwnd, DWORD attribute, LPCVOID value, DWORD size);
void ApplyDarkTitleBar(HWND hwnd);
std::wstring BuildDiagnosticText();
bool EnergyIoctl(uint32_t function, uint32_t& result);
bool ProbeKeyboard(uint32_t& capability);
bool ReadKeyboardLevel(int& level);
bool SetKeyboardLevel(int level);
LRESULT CALLBACK LidProbeProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
bool QueryLidState(bool& known);
int DesiredLevel();
void ApplyKbdLevel(bool force);
void ScheduleNextTimer();
void ApplyUserChange();
void ToggleSyncEnabled();
void ToggleTimerEnabled();
void EngineTick(ULONGLONG now);
void UpdateScreenBrightness(int value);
LRESULT CALLBACK LowLevelKeyboardProc(int code, WPARAM wParam, LPARAM lParam);
bool RegisterMouseRawInput(bool enable);
void UpdateHooks();
void OnLidStateChanged(bool open);
int MonitorDpi(HMONITOR monitor);
bool MonitorWorkArea(HMONITOR monitor, RECT& work);
std::wstring ModuleDir();
std::wstring ModulePath(const wchar_t* name);
bool RunEntryExists();
bool SetAutostart(bool enable);
void ShowError(const wchar_t* text);
bool PersistFields( std::initializer_list<std::pair<const wchar_t*, DWORD>> fields);
bool PersistField(const wchar_t* name, DWORD value);
bool SelectImportKeys(const std::wstring& list, bool byNumber, const int keys[], int presentCount, bool selected[kSetCount], std::wstring& error);
void BuildTrayTip(std::wstring& tip);
void EnsureTrayIcon();
void UpdateTrayTip();
void ShowMainWindow();
void SetScreenBrightness(int target);
void ApplyPendingBrightness();
void OnMenuCommand(UINT cmd);
void ShowTrayMenu();
void AddRoundRect(GraphicsPath& path, REAL x, REAL y, REAL w, REAL h, REAL radius);
void DrawCard(Graphics& graphics, const RECT& rect);
void DrawSwitch(HDC dc, const RECT& rc, bool on, bool focus);
void DrawSegment(HDC dc, const RECT& rc, const wchar_t* text, bool selected, bool focus, HFONT font);
void DrawStepButton(HDC dc, const RECT& rc, const wchar_t* glyph, bool focus);
void DrawLabel(HDC dc, const std::wstring& text, const RECT& rect, HFONT font, COLORREF color, UINT flags);
void PlaceStepper(RECT& dec, RECT& inc, int rowTop, int rightEdge);
LayoutRects ComputeLayout(int width, int height);
void PaintWindow(HWND hwnd);
UiState MakeUiState();
void InvalidateAllControls();
NamesState MakeNamesState();
void Refresh(bool forceGui = false);
void RefreshTheme();
HFONT MakeFont(int pixelHeight, int weight, const wchar_t* face);
void CreateAppFonts();
void DeleteAppFonts();
void RecreateAppFonts();
LRESULT CALLBACK ButtonSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR);
HWND MakeButton(HINSTANCE inst, HWND parent, int id, const wchar_t* name);
void CreateControls(HWND hwnd);
void Layout(int width, int height);
int LayoutContentHeight();
void UpdateScrollBar(HWND hwnd, int clientH);
void ScrollTo(HWND hwnd, int pos);
void EnsureGuiCreated();
void DestroyGui();
void OnExportClicked();
void DrawImportCheckRow(HDC dc, const RECT& rc, const wchar_t* text, bool checked, bool focus);
void DrawDialogButton(HDC dc, const RECT& rc, const wchar_t* text, bool primary, bool focus);
int ImportDialogClientHeight(const ImportDialogContext& ctx);
void LayoutImportDialog(ImportDialogContext& ctx, int width);
LRESULT CALLBACK ImportWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
void PaintThemedMessage(HWND hwnd, ThemedMessageContext& ctx);
LRESULT CALLBACK MessageWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
AdjustWindowRectExForDpiFn GetAdjustForDpi();
void ComputePopupPlacement(HWND owner, int clientW, int clientH, DWORD style, DWORD exStyle, int& x, int& y, int& outerW, int& outerH);
void RunModalPopup(HWND popup, HWND owner);
void ShowThemedMessage(HWND owner, const std::wstring& message, bool error, const wchar_t* title = nullptr, bool showProjectLink = false, bool showUpdateCheck = false);
bool ShowImportDialog(HWND owner, ImportDialogContext& ctx);
void OnImportClicked();
void OnCommand(int id, int code);
void ReloadFromRegistry();
void OnTimer();
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

int RunSelfCheck();

#ifdef KEYBACKLIGHTSYNC_CLI
int CliMain(int argc, wchar_t** argv);
#endif

}  // namespace kbs

