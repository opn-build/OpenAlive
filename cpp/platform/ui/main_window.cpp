#include "platform/ui/main_window.hpp"

#include "core/version.h"
#include "platform/system_clock.hpp"
#include "platform/ui/dpi.hpp"

#include <dwmapi.h>

#include <uxtheme.h>
#include <windowsx.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <numbers>
#include <system_error>

namespace oa {
namespace {

// The measures of the design, in pixels at 96 dpi (ADR 0022).
constexpr int kWidth = 440;  // of the client area, in every language (ADR 0023)
constexpr int kHeight = 340;
constexpr int kCaption = 32;  // the title bar the window draws (ADR 0023)
constexpr int kTabsHeight = 36;
constexpr int kToggle = 36;  // the theme button, 4 from the right edge

constexpr const wchar_t* kClass = L"OpenAliveMain";
constexpr const wchar_t* kDonateUrl = L"https://ko-fi.com/openalive";
constexpr UINT_PTR kRefreshTimer = 1;
// The console (ADR 0023): the cursor blinks at the rate of the text caret, and a letter
// appears every 28 ms while an entry is typed, then a pause before the cursor goes back.
constexpr UINT_PTR kConsoleTimer = 2;
constexpr UINT kTypingFrame = 28;
constexpr ULONGLONG kTypedPause = 150;
constexpr std::size_t kMostWaiting = 3;
constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;

struct Spec {
    ControlId id;
    const wchar_t* type;
    DWORD style;
    std::optional<StringKey> text;
};

// Cut with an ellipsis if it does not fit; then a tooltip shows it whole (ADR 0023).
constexpr DWORD kLabel = SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_NOTIFY;
constexpr DWORD kDrawn = SS_OWNERDRAW | SS_NOPREFIX;  // its text is for screen readers, & included
constexpr DWORD kPush = BS_PUSHBUTTON | WS_TABSTOP;
constexpr DWORD kCheck = BS_AUTOCHECKBOX | WS_TABSTOP;
constexpr DWORD kEdit = ES_AUTOHSCROLL | WS_TABSTOP;
constexpr DWORD kNumber = kEdit | ES_NUMBER;
constexpr DWORD kList = CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_TABSTOP | WS_VSCROLL;

// In the order of ControlId.
constexpr Spec kSpecs[] = {
    {kTabs, WC_TABCONTROLW, WS_TABSTOP | TCS_FIXEDWIDTH, {}},
    {kThemeToggle, WC_BUTTONW, BS_OWNERDRAW | WS_TABSTOP, StringKey("status.theme_toggle")},

    {kBadge, WC_BUTTONW, kPush, {}},
    {kNextEvent, WC_STATICW, kDrawn, {}},
    {kLog, WC_STATICW, kDrawn, {}},

    {kWorkTitle, WC_STATICW, kDrawn, StringKey("schedule.work_hours")},
    {kScheduleOn, WC_BUTTONW, kCheck, StringKey("schedule.master_toggle")},
    {kWorkStartLabel, WC_STATICW, kLabel, StringKey("schedule.start")},
    {kWorkStart, WC_EDITW, kEdit, {}},
    {kWorkEndLabel, WC_STATICW, kLabel, StringKey("schedule.end")},
    {kWorkEnd, WC_EDITW, kEdit, {}},
    {kLunchTitle, WC_STATICW, kDrawn, StringKey("schedule.lunch_section")},
    {kLunchOn, WC_BUTTONW, kCheck, StringKey("schedule.lunch_toggle")},
    {kLunchStartLabel, WC_STATICW, kLabel, StringKey("schedule.start")},
    {kLunchStart, WC_EDITW, kEdit, {}},
    {kLunchEndLabel, WC_STATICW, kLabel, StringKey("schedule.end")},
    {kLunchEnd, WC_EDITW, kEdit, {}},
    {kSaveSchedule, WC_BUTTONW, kPush, StringKey("schedule.save_btn")},
    {kScheduleMessage, WC_STATICW, kDrawn | SS_NOTIFY, {}},  // the tooltip needs the pointer

    {kMouseTitle, WC_STATICW, kDrawn, StringKey("settings.group_input")},
    {kPixelsLabel, WC_STATICW, kLabel, StringKey("settings.pixels")},
    {kPixels, WC_EDITW, kNumber, {}},
    {kIntervalLabel, WC_STATICW, kLabel, StringKey("settings.interval")},
    {kInterval, WC_EDITW, kNumber, {}},
    {kKeyOn, WC_BUTTONW, kCheck, StringKey("settings.key_toggle")},
    {kKeyLabel, WC_STATICW, kLabel, StringKey("settings.key_label")},
    {kKey, WC_COMBOBOXW, kList, {}},
    {kLanguageTitle, WC_STATICW, kDrawn, StringKey("settings.group_general")},
    {kLanguageLabel, WC_STATICW, kLabel, StringKey("settings.lang_label")},
    {kLanguage, WC_COMBOBOXW, kList, {}},
    {kThemeLabel, WC_STATICW, kLabel, StringKey("settings.theme_label")},
    {kTheme, WC_COMBOBOXW, kList, {}},
    {kMinimize, WC_BUTTONW, kCheck, StringKey("settings.minimize")},
    {kAutostart, WC_BUTTONW, kCheck, StringKey("settings.autostart")},
    {kStartActive, WC_BUTTONW, kCheck, StringKey("settings.start_active")},
    {kSaveSettings, WC_BUTTONW, kPush, StringKey("settings.save_btn")},
    {kSettingsMessage, WC_STATICW, kDrawn | SS_NOTIFY, {}},

    {kSupportTitle, WC_STATICW, kDrawn, StringKey("support.title")},
    {kSupportBody, WC_STATICW, kDrawn, {}},
    {kSupportLink, WC_BUTTONW, kPush, {}},
    {kDonate, WC_BUTTONW, kPush, StringKey("support.donate_btn")},
    {kUpdateCheck, WC_BUTTONW, kCheck, StringKey("support.updates")},
};
static_assert(std::size(kSpecs) == kControlEnd - kTabs);

bool is_control(int id) { return id >= kTabs && id < kControlEnd; }
const Spec& spec_of(int id) { return kSpecs[id - kTabs]; }

constexpr StringKey kTabTexts[] = {"tab.status", "tab.schedule", "tab.settings", "tab.support"};
constexpr int kSupportTab = 3;  // a heart; its text is for screen readers

// In the order of ThemeChoice.
constexpr StringKey kThemeTexts[] = {"settings.theme_system", "settings.theme_light", "settings.theme_dark"};
static_assert(std::size(kThemeTexts) == kThemeNames.size());

Page page_of(int id) {
    if (id < kWorkTitle) return Page::status;
    if (id < kMouseTitle) return Page::schedule;
    if (id < kSupportTitle) return Page::settings;
    return Page::support;
}

bool is_title(int id) { return id == kWorkTitle || id == kLunchTitle || id == kMouseTitle || id == kLanguageTitle; }
bool is_message(int id) { return id == kScheduleMessage || id == kSettingsMessage; }

// The rest is on the background.
bool is_on_card(int id) {
    return !is_title(id) && ((id > kWorkTitle && id < kSaveSchedule) || (id > kMouseTitle && id < kSaveSettings));
}

bool is_type(int id, const wchar_t* type) { return std::wstring_view(spec_of(id).type) == type; }
bool is_check(int id) {
    return is_control(id) && is_type(id, WC_BUTTONW) && (spec_of(id).style & BS_TYPEMASK) == BS_AUTOCHECKBOX;
}
bool is_label(int id) { return is_type(id, WC_STATICW) && spec_of(id).style == kLabel; }
// The labels of the second rank, as Start, End and Key.
bool is_dim_label(int id) {
    return id == kWorkStartLabel || id == kWorkEndLabel || id == kLunchStartLabel || id == kLunchEndLabel || id == kKeyLabel;
}

COLORREF mix(COLORREF from, COLORREF to, float amount) {
    const auto part = [&](int a, int b) { return static_cast<BYTE>(std::lround(a + (b - a) * amount)); };
    return RGB(part(GetRValue(from), GetRValue(to)), part(GetGValue(from), GetGValue(to)), part(GetBValue(from), GetBValue(to)));
}

std::int64_t to_number(std::string_view text) {
    std::int64_t number = 0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

// The design shows labels without their colon, which every language of v1.3.0 has.
std::string without_colon(std::string text) {
    for (const std::string_view colon : {":", "\uff1a"}) {
        if (text.ends_with(colon)) text.resize(text.size() - colon.size());
    }
    for (const std::string_view space : {" ", "\u00a0", "\u202f"}) {
        if (text.ends_with(space)) text.resize(text.size() - space.size());
    }
    return text;
}

std::wstring window_text(HWND window) {
    std::wstring text(static_cast<std::size_t>(GetWindowTextLengthW(window)) + 1, L'\0');
    text.resize(static_cast<std::size_t>(GetWindowTextW(window, text.data(), static_cast<int>(text.size()))));
    return text;
}

}  // namespace

MainWindow::MainWindow(const std::wstring& title, const Settings& settings, const Lang& lang, WindowEvents events)
    : settings_(settings), lang_(lang), events_(std::move(events)) {
    const INITCOMMONCONTROLSEX controls{sizeof controls, ICC_STANDARD_CLASSES | ICC_TAB_CLASSES};
    InitCommonControlsEx(&controls);

    WNDCLASSEXW type{.cbSize = sizeof type};
    type.lpfnWndProc = procedure;
    type.hInstance = GetModuleHandleW(nullptr);
    type.hIcon = LoadIconW(type.hInstance, MAKEINTRESOURCEW(1));
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.lpszClassName = kClass;
    RegisterClassExW(&type);
    // About the final size, so that Windows chooses a place where it fits.
    const int system_dpi = dpi_of(GetDesktopWindow());
    window_ = CreateWindowExW(WS_EX_CONTROLPARENT, kClass, title.c_str(), kStyle, CW_USEDEFAULT, CW_USEDEFAULT,
                              MulDiv(kWidth + 16, system_dpi, 96), MulDiv(kHeight + 40, system_dpi, 96), nullptr, nullptr,
                              type.hInstance, nullptr);
    if (!window_) throw std::system_error(static_cast<int>(GetLastError()), std::system_category());

    dpi_ = dpi_of(window_);
    create_controls();
    load_theme();
    make_fonts();
    SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    retranslate();
    load_forms();
    show_page();
}

MainWindow::~MainWindow() {
    SetWindowLongPtrW(window_, GWLP_USERDATA, 0);
    DestroyWindow(window_);
    UnregisterClassW(kClass, GetModuleHandleW(nullptr));
}

void MainWindow::create_controls() {
    for (const Spec& spec : kSpecs) {
        const HWND control = CreateWindowExW(0, spec.type, L"", WS_CHILD | spec.style, 0, 0, 0, 0, window_,
                                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(spec.id)), GetModuleHandleW(nullptr), nullptr);
        if (!control) throw std::system_error(static_cast<int>(GetLastError()), std::system_category());
    }
    tooltips_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT,
                                CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, window_, nullptr, GetModuleHandleW(nullptr), nullptr);
    ShowWindow(item(kTabs), SW_SHOWNA);
    ShowWindow(item(kThemeToggle), SW_SHOWNA);
    for (int i = 0; i < static_cast<int>(std::size(kTabTexts)); ++i) {
        wchar_t empty[] = L"";
        TCITEMW tab{.mask = TCIF_TEXT, .pszText = empty};
        TabCtrl_InsertItem(item(kTabs), i, &tab);
    }
    for (const Language& language : kLanguages)
        SendMessageW(item(kLanguage), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(to_wide(language.label).c_str()));
    for (const int id : {kKey, kLanguage, kTheme}) SendMessageW(item(id), CB_SETMINVISIBLE, 12, 0);
    for (const int id : {kWorkStart, kWorkEnd, kLunchStart, kLunchEnd}) SendMessageW(item(id), EM_LIMITTEXT, 5, 0);
    for (const int id : {kPixels, kInterval}) SendMessageW(item(id), EM_LIMITTEXT, 4, 0);
    for (const int id : {kTabs, kKey, kLanguage, kTheme, kPixels, kInterval, kWorkStart, kWorkEnd, kLunchStart, kLunchEnd})
        SetWindowSubclass(item(id), child_procedure, static_cast<UINT_PTR>(id), reinterpret_cast<DWORD_PTR>(this));
}

void MainWindow::make_fonts() {
    const auto font = [&](int pixels, int weight, const wchar_t* face = L"Segoe UI", BOOL underline = FALSE) {
        return GdiObject<HFONT>(CreateFontW(-px(pixels), 0, 0, 0, weight, FALSE, underline, FALSE, DEFAULT_CHARSET,
                                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face));
    };
    // The controls use the old ones until they get the new ones.
    const auto old = std::array{std::move(font_), std::move(font_strong_), std::move(font_message_), std::move(font_group_),
                                std::move(font_toggle_), std::move(font_title_), std::move(font_link_)};
    font_ = font(13, FW_NORMAL);
    font_strong_ = font(13, FW_SEMIBOLD);
    font_small_ = font(11, FW_NORMAL);
    font_message_ = font(12, FW_NORMAL);
    font_group_ = font(11, FW_SEMIBOLD);
    font_chip_ = font(12, FW_SEMIBOLD);
    font_toggle_ = font(22, FW_BOLD);
    font_title_ = font(15, FW_SEMIBOLD);
    font_link_ = font(13, FW_NORMAL, L"Segoe UI", TRUE);
    font_log_ = font(12, FW_NORMAL, L"Consolas");
    font_console_title_ = font(11, FW_NORMAL, L"Consolas");  // it has no 500
    font_caption_ = font(12, FW_SEMIBOLD);
    font_version_ = font(11, FW_NORMAL, L"Consolas");
    // The icon of the title bar, at this scaling.
    HICON icon = nullptr;
    LoadIconWithScaleDown(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), px(16), px(16), &icon);
    small_icon_.reset(icon);
    for (const Spec& spec : kSpecs) {
        const int id = spec.id;
        HFONT chosen = font_.get();
        if (id == kBadge)
            chosen = font_toggle_.get();
        else if (id == kSupportLink)
            chosen = font_link_.get();
        else if (id == kSaveSchedule || id == kSaveSettings || id == kDonate || id == kUpdateCheck || id == kTabs)
            chosen = font_strong_.get();
        else if (is_title(id))
            chosen = font_group_.get();
        else if (id == kSupportTitle)
            chosen = font_title_.get();
        else if (is_message(id))
            chosen = font_message_.get();
        SendMessageW(item(id), WM_SETFONT, reinterpret_cast<WPARAM>(chosen), FALSE);
    }
}

void MainWindow::load_theme() {
    theme_ = current_theme(find_theme(settings_.theme).value_or(ThemeChoice::system));
    background_.reset(CreateSolidBrush(theme_.background));
    card_.reset(CreateSolidBrush(theme_.card));
    field_.reset(CreateSolidBrush(theme_.field));
    apply_theme(window_, theme_);
    // High contrast keeps the title bar of the system, in its colors.
    own_caption_ = !theme_.high_contrast;
    extend_frame();
    SetWindowPos(window_, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    // The open lists and their scroll bars follow the dark theme.
    for (const int id : {kKey, kLanguage, kTheme}) SetWindowTheme(item(id), theme_.dark ? L"DarkMode_CFD" : nullptr, nullptr);
}

void MainWindow::reload_theme() {
    const bool caption = own_caption_;
    load_theme();
    if (own_caption_ != caption) lay_out();
    RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void MainWindow::show_saved_theme() {
    const ThemeChoice choice = find_theme(settings_.theme).value_or(ThemeChoice::system);
    SendMessageW(item(kTheme), CB_SETCURSEL, static_cast<WPARAM>(choice), 0);
    reload_theme();
}

void MainWindow::show_saved_autostart() { set_checked(kAutostart, settings_.start_with_windows); }

const ToneColors& MainWindow::tone() const { return theme_.tones[static_cast<std::size_t>(look_of(status_).tone)]; }

// The frame of the system comes down over the band of the title, so that it keeps its
// shadow and its buttons.
void MainWindow::extend_frame() const {
    const MARGINS margins{0, 0, caption(), 0};
    DwmExtendFrameIntoClientArea(window_, &margins);
}

// Showing and hiding

void MainWindow::show() {
    events_.refresh();
    ShowWindow(window_, SW_RESTORE);
    SetForegroundWindow(GetLastActivePopup(window_));
    SetTimer(window_, kRefreshTimer, 10'000, nullptr);
    run_console();
}

void MainWindow::hide() {
    KillTimer(window_, kRefreshTimer);  // nobody sees the texts
    ShowWindow(window_, SW_HIDE);
    run_console();
}

Page MainWindow::page() const { return static_cast<Page>(TabCtrl_GetCurSel(item(kTabs))); }

void MainWindow::select_page(int index) {
    if (index == TabCtrl_GetCurSel(item(kTabs)) || !confirm_leave()) return;
    TabCtrl_SetCurSel(item(kTabs), index);
    clear_messages();
    show_page();
}

void MainWindow::show_page() {
    const Page current = page();
    for (const Spec& spec : kSpecs) {
        if (spec.id == kTabs || spec.id == kThemeToggle) continue;
        const bool shown = page_of(spec.id) == current && (spec.id != kUpdateCheck || offers_update_notice());
        ShowWindow(item(spec.id), shown ? SW_SHOWNA : SW_HIDE);
    }
    InvalidateRect(window_, nullptr, FALSE);
    InvalidateRect(item(kTabs), nullptr, FALSE);
    run_console();
}

// Texts

void MainWindow::set_text(int id, std::string_view text) {
    const std::wstring wide = to_wide(text);
    if (window_text(item(id)) == wide) return;
    SetWindowTextW(item(id), wide.c_str());
    InvalidateRect(item(id), nullptr, TRUE);
}

std::string MainWindow::text_of(int id) const { return to_utf8(window_text(item(id))); }

// In capitals, as the language writes them.
std::wstring MainWindow::upper(const std::wstring& text) const {
    const std::wstring locale = to_wide(kLanguages[static_cast<std::size_t>(lang_)].code);
    std::wstring out(text.size() * 2 + 1, L'\0');
    const int size = LCMapStringEx(locale.c_str(), LCMAP_UPPERCASE | LCMAP_LINGUISTIC_CASING, text.c_str(),
                                   static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()), nullptr, nullptr, 0);
    if (size <= 0) return text;
    out.resize(static_cast<std::size_t>(size));
    return out;
}

void MainWindow::update(Status status, const NextEvent& event, int minute_of_day) {
    const bool new_status = status != status_;
    const bool moved = new_status || event.kind != event_.kind || event.minutes != event_.minutes || minute_of_day != minute_;
    status_ = status;
    event_ = event;
    minute_ = minute_of_day;
    next_event_ = next_event_text(lang_, event);
    // The controls are painted; screen readers read these texts.
    set_text(kBadge, text(lang_, look_of(status).title));
    std::string about = text(lang_, "status.next_event", {{"event", next_event_}});
    if (const std::string summary = schedule_summary(lang_, settings_); !summary.empty()) about += "\n" + summary;
    set_text(kNextEvent, about);
    set_text(kLog, std::string(text(lang_, "status.activity")) + "\n" + log_.previous() + "\n" + log_.current() +
                       "\n\u2192 " + next_event_);
    // Without a new text, the mark on the bar or the colors may still have moved.
    if (new_status) InvalidateRect(item(kTabs), nullptr, FALSE);
    if (moved) {
        for (const int id : {kBadge, kNextEvent, kLog}) InvalidateRect(item(id), nullptr, FALSE);
    }
}

// A new entry is typed if someone can see it; else it appears whole (ADR 0023).
void MainWindow::add_log(std::string_view message) {
    waiting_.push_back({local_time_of_day(), std::string(message)});
    if (!animates() || waiting_.size() > kMostWaiting) {
        finish_typing();
    } else if (!typing_) {
        type_next();
    }
    run_console();
}

bool MainWindow::animates() const {
    if (!IsWindowVisible(window_) || IsIconic(window_) || page() != Page::status) return false;
    if (forced_animations) return *forced_animations;
    BOOL on = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0);
    return on;
}

void MainWindow::type_next() {
    const Waiting next = std::move(waiting_.front());
    waiting_.pop_front();
    log_.add(next.time, next.message);
    typed_ = 0;
    typing_ = true;
    pause_until_ = 0;
    update(status_, event_, minute_);  // screen readers get the whole entry at once
}

// Whatever is typed or waiting appears whole.
void MainWindow::finish_typing() {
    for (const Waiting& entry : waiting_) log_.add(entry.time, entry.message);
    waiting_.clear();
    typing_ = false;
    pause_until_ = 0;
    update(status_, event_, minute_);
    InvalidateRect(item(kLog), nullptr, FALSE);
}

// One timer, only while it shows something that moves.
void MainWindow::run_console() {
    const UINT blink = blink_time();
    const UINT wanted = !animates() ? 0 : typing_ ? kTypingFrame : blink == INFINITE ? 0 : blink;
    if (wanted == console_frame_) return;
    if (wanted == 0) {
        KillTimer(window_, kConsoleTimer);
        if (typing_ || !waiting_.empty()) finish_typing();
    } else {
        SetTimer(window_, kConsoleTimer, wanted, nullptr);
    }
    console_frame_ = wanted;
    cursor_lit_ = true;  // a blink starts on
    InvalidateRect(item(kLog), nullptr, FALSE);
}

void MainWindow::on_console_timer() {
    if (!typing_) {
        // Only the cursor, straight on the control: nothing else changes.
        cursor_lit_ = !cursor_lit_;
        const COLORREF color = cursor_color();
        const HWND log = item(kLog);
        const HDC dc = GetDC(log);
        const RECT cursor = prompt_cursor();
        SetDCBrushColor(dc, color);
        FillRect(dc, &cursor, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        ReleaseDC(log, dc);
        return;
    }
    const std::size_t length = to_wide(split_log(log_.current()).message).size();
    if (typed_ < length) {
        ++typed_;
        RECT line = log_row(1);
        line.left = 0;
        InvalidateRect(item(kLog), &line, FALSE);
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (pause_until_ == 0) {
        pause_until_ = now + kTypedPause;
        return;
    }
    if (now < pause_until_) return;
    typing_ = false;
    pause_until_ = 0;
    if (!waiting_.empty()) type_next();
    InvalidateRect(item(kLog), nullptr, FALSE);
    run_console();
}

// The rows of the console, from 0 at the top, in its control.
RECT MainWindow::log_row(int index) const {
    RECT client;
    GetClientRect(item(kLog), &client);
    const int top = px(32) + index * px(20);
    return {px(13), top, client.right - px(13), top + px(20)};
}

RECT MainWindow::prompt_cursor() const {
    const RECT row = log_row(3);
    const int left = row.left + text_width(L"$", font_log_.get()) + px(10);
    const int top = row.top + (px(20) - px(13)) / 2;
    return {left, top, left + px(7), top + px(13)};
}

UINT MainWindow::blink_time() {
    if (forced_blink_time) return *forced_blink_time;
    const UINT time = GetCaretBlinkTime();
    return time == 0 ? INFINITE : time;  // 0: Windows could not say
}

// On or off, as the caret of a text field: each tick of the timer turns it over.
// Without a timer, or while it types, the cursor stays on.
bool MainWindow::cursor_on() const { return console_frame_ == 0 || typing_ || cursor_lit_; }

COLORREF MainWindow::cursor_color() const { return cursor_on() ? tone().accent : theme_.console.background; }

void MainWindow::retranslate() {
    for (int i = 0; i < static_cast<int>(std::size(kTabTexts)); ++i) {
        std::wstring label = to_wide(text(lang_, kTabTexts[i]));
        TCITEMW tab{.mask = TCIF_TEXT, .pszText = label.data()};
        TabCtrl_SetItem(item(kTabs), i, &tab);
    }
    for (const Spec& spec : kSpecs) {
        if (!spec.text) continue;
        const std::string_view words = text(lang_, *spec.text);
        set_text(spec.id, is_label(spec.id) ? without_colon(std::string(words)) : words);
    }
    const LinkedText support = split_link(text(lang_, "support.body"));
    set_text(kSupportBody, support.before + support.link + support.after);
    set_text(kSupportLink, support.link);
    link_url_ = to_wide(support.url);

    const auto refill = [&](int id, std::size_t count, auto label) {
        const LRESULT selected = SendMessageW(item(id), CB_GETCURSEL, 0, 0);
        SendMessageW(item(id), CB_RESETCONTENT, 0, 0);
        for (std::size_t i = 0; i < count; ++i)
            SendMessageW(item(id), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(to_wide(label(i)).c_str()));
        SendMessageW(item(id), CB_SETCURSEL, static_cast<WPARAM>(selected), 0);
    };
    refill(kKey, kKeyNames.size(), [&](std::size_t i) { return key_label(lang_, static_cast<Key>(i)); });
    refill(kTheme, kThemeNames.size(), [&](std::size_t i) { return text(lang_, kThemeTexts[i]); });
    update(status_, event_, minute_);
    lay_out();
}

// Forms

void MainWindow::set_checked(int id, bool on) const { SendMessageW(item(id), BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); }
bool MainWindow::is_checked(int id) const { return SendMessageW(item(id), BM_GETCHECK, 0, 0) == BST_CHECKED; }

void MainWindow::load_forms() {
    const ScheduleForm schedule = ScheduleForm::from(settings_);
    set_checked(kScheduleOn, schedule.enabled);
    set_text(kWorkStart, schedule.work_start);
    set_text(kWorkEnd, schedule.work_end);
    set_checked(kLunchOn, schedule.lunch_enabled);
    set_text(kLunchStart, schedule.lunch_start);
    set_text(kLunchEnd, schedule.lunch_end);

    const SettingsForm settings = SettingsForm::from(settings_, lang_);
    set_text(kPixels, std::to_string(settings.pixels));
    set_text(kInterval, std::to_string(settings.interval));
    set_checked(kKeyOn, settings.key_enabled);
    SendMessageW(item(kKey), CB_SETCURSEL, settings.key.value_or(0), 0);
    SendMessageW(item(kLanguage), CB_SETCURSEL, settings.language.value_or(0), 0);
    set_checked(kMinimize, settings.minimize_on_close);
    set_checked(kAutostart, settings.start_with_windows);
    set_checked(kStartActive, settings.start_active);
    SendMessageW(item(kTheme), CB_SETCURSEL, settings.theme, 0);
    set_checked(kUpdateCheck, settings_.update_check);
    sync_enabled();
}

ScheduleForm MainWindow::schedule_form() const {
    return {is_checked(kScheduleOn), text_of(kWorkStart),  text_of(kWorkEnd),
            is_checked(kLunchOn),    text_of(kLunchStart), text_of(kLunchEnd)};
}

SettingsForm MainWindow::settings_form() const {
    const auto selected = [&](int id) -> std::optional<std::size_t> {
        const LRESULT index = SendMessageW(item(id), CB_GETCURSEL, 0, 0);
        if (index < 0) return {};
        return static_cast<std::size_t>(index);
    };
    return {to_number(text_of(kPixels)), to_number(text_of(kInterval)), is_checked(kKeyOn),    selected(kKey),
            selected(kLanguage),         is_checked(kMinimize),         is_checked(kAutostart), is_checked(kStartActive),
            selected(kTheme).value_or(0)};
}

bool MainWindow::has_unsaved_changes() const {
    switch (page()) {
        case Page::schedule:
            return schedule_form().differs_from(settings_);
        case Page::settings:
            return settings_form().differs_from(settings_, lang_);
        default:
            return false;
    }
}

bool MainWindow::save() {
    const bool schedule = page() == Page::schedule;
    const Message message = schedule ? events_.save_schedule(schedule_form()) : events_.save_settings(settings_form());
    show_message(schedule ? kScheduleMessage : kSettingsMessage, message);
    return message.ok;
}

bool MainWindow::confirm_leave() {
    if (asking_) return false;
    if (!has_unsaved_changes()) return true;
    const std::wstring title = to_wide(text(lang_, "dialog.unsaved_title"));
    const std::wstring question =
        to_wide(text(lang_, "dialog.unsaved_msg", {{"tab", text(lang_, kTabTexts[static_cast<std::size_t>(page())])}}));
    asking_ = true;
    const int answer = MessageBoxW(window_, question.c_str(), title.c_str(), MB_YESNOCANCEL | MB_ICONQUESTION);
    asking_ = false;
    if (answer == IDYES) return save();
    if (answer != IDNO) return false;
    load_forms();
    return true;
}

void MainWindow::sync_enabled() {
    const bool schedule = is_checked(kScheduleOn);
    const bool lunch = schedule && is_checked(kLunchOn);
    for (const int id : {kWorkStart, kWorkEnd, kLunchOn}) EnableWindow(item(id), schedule);
    for (const int id : {kLunchStart, kLunchEnd}) EnableWindow(item(id), lunch);
    EnableWindow(item(kKey), is_checked(kKeyOn));
    // The frames and the labels look like their fields.
    InvalidateRect(window_, nullptr, FALSE);
    for (const int id : {kWorkStartLabel, kWorkEndLabel, kLunchStartLabel, kLunchEndLabel, kKeyLabel})
        InvalidateRect(item(id), nullptr, TRUE);
}

void MainWindow::show_message(int id, const Message& message) {
    (id == kScheduleMessage ? schedule_message_ok_ : settings_message_ok_) = message.ok;
    set_text(id, message.text);
    InvalidateRect(item(id), nullptr, TRUE);
    // In three lines it may still not fit; then it ends with an ellipsis (ADR 0023).
    const HWND control = item(id);
    TTTOOLINFOW tool{.cbSize = sizeof tool, .uFlags = TTF_IDISHWND | TTF_SUBCLASS, .hwnd = window_,
                     .uId = reinterpret_cast<UINT_PTR>(control)};
    SendMessageW(tooltips_, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
    if (!message_fits(id)) {
        std::wstring whole = window_text(control);
        tool.lpszText = whole.data();
        SendMessageW(tooltips_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
    }
}

bool MainWindow::message_fits(int id) const {
    RECT r;
    GetClientRect(item(id), &r);
    const HDC dc = GetDC(window_);
    const HGDIOBJ old = SelectObject(dc, font_message_.get());
    RECT needed{0, 0, r.right, 0};
    DrawTextW(dc, window_text(item(id)).c_str(), -1, &needed, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, old);
    ReleaseDC(window_, dc);
    return needed.bottom <= r.bottom && needed.right <= r.right;
}

void MainWindow::clear_messages() {
    set_text(kScheduleMessage, "");
    set_text(kSettingsMessage, "");
}

// Messages

LRESULT CALLBACK MainWindow::procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!self) return DefWindowProcW(window, message, wparam, lparam);
    try {
        return self->on_message(message, wparam, lparam);
    } catch (...) {
        return 0;  // an exception must not cross the window procedure
    }
}

LRESULT MainWindow::on_message(UINT message, WPARAM wparam, LPARAM lparam) {
    // The buttons of the title bar: only the messages of the pointer reach them.
    const bool pointer = message == WM_NCHITTEST || (message >= WM_NCMOUSEMOVE && message <= WM_NCXBUTTONDBLCLK) ||
                         message == WM_NCMOUSEHOVER || message == WM_NCMOUSELEAVE || message == WM_MOUSEMOVE;
    if (own_caption_ && pointer) {
        LRESULT result = 0;
        if (DwmDefWindowProc(window_, message, wparam, lparam, &result)) return result;
    }
    switch (message) {
        case WM_NCCALCSIZE:
            // Without the title bar of the system: the client area takes its place, and the
            // window draws its own (ADR 0023).
            if (wparam && own_caption_) {
                auto& sizes = *reinterpret_cast<NCCALCSIZE_PARAMS*>(lparam);
                const LONG top = sizes.rgrc[0].top;
                DefWindowProcW(window_, message, wparam, lparam);
                sizes.rgrc[0].top = top;
                return 0;
            }
            break;
        case WM_NCHITTEST: {
            const LRESULT where = DefWindowProcW(window_, message, wparam, lparam);
            if (!own_caption_ || where != HTCLIENT) return where;
            POINT at{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
            ScreenToClient(window_, &at);
            if (at.y >= caption()) return where;
            return at.x < px(30) ? HTSYSMENU : HTCAPTION;  // the icon opens the menu of the window
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            paint();
            return 0;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
            return color_text(reinterpret_cast<HDC>(wparam), GetDlgCtrlID(reinterpret_cast<HWND>(lparam)));
        case WM_CTLCOLORLISTBOX:
            return reinterpret_cast<LRESULT>(field_.get());
        case WM_DRAWITEM: {
            const auto& draw = *reinterpret_cast<const DRAWITEMSTRUCT*>(lparam);
            const int id = static_cast<int>(draw.CtlID);
            if (draw.CtlType == ODT_COMBOBOX) {
                if (draw.itemState & ODS_COMBOBOXEDIT)
                    InvalidateRect(draw.hwndItem, nullptr, FALSE);  // paint_combo() draws all of it
                else
                    paint_list_item(draw);
            } else if (id == kNextEvent) {
                paint_event(draw);
            } else if (id == kThemeToggle) {
                paint_toggle(draw);
            } else if (id == kLog) {
                paint_log(draw);
            } else if (is_title(id)) {
                paint_title(draw);
            } else if (is_message(id)) {
                paint_message(draw);
            } else if (id == kSupportTitle) {
                paint_support_title(draw);
            } else if (id == kSupportBody) {
                paint_support_body(draw);
            }
            return TRUE;
        }
        case WM_SETCURSOR:
            if (const auto under = reinterpret_cast<HWND>(wparam); under == item(kSupportLink) || under == item(kUpdateCheck)) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            break;
        case WM_COMMAND:
            on_command(LOWORD(wparam), HIWORD(wparam));
            return 0;
        case WM_NOTIFY:
            return on_notify(*reinterpret_cast<const NMHDR*>(lparam), lparam);

        case WM_SIZE:
            if (wparam == SIZE_MINIMIZED) events_.minimized();
            run_console();
            return 0;
        case WM_SHOWWINDOW:
            // After the change: the window is still hidden, or still visible, here.
            PostMessageW(window_, WM_APP, 0, 0);
            break;
        case WM_APP:
            run_console();
            return 0;
        case WM_GETMINMAXINFO:
            // Windows would cut what does not fit on the screen. This way the window can
            // be moved to reach it.
            reinterpret_cast<MINMAXINFO*>(lparam)->ptMaxTrackSize = {30'000, 30'000};
            return 0;
        case WM_CLOSE:
            events_.close();
            return 0;
        case WM_TIMER:
            if (wparam == kConsoleTimer)
                on_console_timer();
            else
                events_.refresh();
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wparam) == WA_INACTIVE) last_focus_ = GetFocus();
            extend_frame();
            InvalidateRect(window_, nullptr, FALSE);  // the title is dimmed when inactive
            break;
        case WM_SETFOCUS:
            SetFocus(IsChild(window_, last_focus_) && IsWindowVisible(last_focus_) && IsWindowEnabled(last_focus_) ? last_focus_
                                                                                                                  : item(kTabs));
            return 0;

        case WM_DPICHANGED: {  // ADR 0018
            dpi_ = HIWORD(wparam);
            make_fonts();
            extend_frame();
            const RECT& suggested = *reinterpret_cast<const RECT*>(lparam);
            SetWindowPos(window_, nullptr, suggested.left, suggested.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            lay_out();
            return 0;
        }
        case WM_SETTINGCHANGE:
        case WM_SYSCOLORCHANGE:
        case WM_THEMECHANGED:
            reload_theme();
            return 0;
    }
    return DefWindowProcW(window_, message, wparam, lparam);
}

void MainWindow::on_command(int id, int code) {
    if (id == IDOK) {  // Enter. On a button or a check box it works as the space bar
        const int focused = GetDlgCtrlID(GetFocus());
        const bool button = focused == kBadge || focused == kThemeToggle || focused == kSaveSchedule ||
                            focused == kSaveSettings || focused == kDonate || focused == kSupportLink;
        if (button || is_check(focused)) SendMessageW(item(focused), BM_CLICK, 0, 0);
        return;
    }
    if (!is_control(id)) return;
    if (is_type(id, WC_EDITW) && (code == EN_SETFOCUS || code == EN_KILLFOCUS)) {
        for (const Frame& field : fields_) {
            if (field.id == id) InvalidateRect(window_, &field.rect, FALSE);
        }
        return;
    }
    // Drawn buttons tell a quick second click apart; it counts as a click, as on the others.
    if (!is_type(id, WC_BUTTONW) || (code != BN_CLICKED && code != BN_DOUBLECLICKED)) return;
    switch (id) {
        case kBadge:
            events_.toggle();
            break;
        case kThemeToggle:
            events_.toggle_theme();
            break;
        case kScheduleOn:
        case kLunchOn:
        case kKeyOn:
            sync_enabled();
            break;
        case kSaveSchedule:
        case kSaveSettings:
            save();
            break;
        case kSupportLink:
            events_.open_url(link_url_);
            break;
        case kDonate:
            events_.open_url(kDonateUrl);
            break;
        case kUpdateCheck:  // saved at once, as the theme button (ADR 0025)
            events_.update_check(is_checked(kUpdateCheck));
            break;
    }
}

LRESULT MainWindow::on_notify(const NMHDR& header, LPARAM lparam) {
    switch (header.code) {
        case TCN_SELCHANGING:  // with the arrow keys; the mouse goes through select_page()
            return !confirm_leave();
        case TCN_SELCHANGE:
            clear_messages();
            show_page();
            return 0;
        case NM_CUSTOMDRAW:
            if (is_control(static_cast<int>(header.idFrom)) && is_type(static_cast<int>(header.idFrom), WC_BUTTONW))
                return paint_button(*reinterpret_cast<const NMCUSTOMDRAW*>(lparam));
            return CDRF_DODEFAULT;
    }
    return 0;
}

LRESULT CALLBACK MainWindow::child_procedure(HWND child, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id,
                                             DWORD_PTR data) {
    auto& self = *reinterpret_cast<MainWindow*>(data);
    if (id == kTabs) return self.on_tabs(message, wparam, lparam);
    if (is_type(static_cast<int>(id), WC_EDITW)) {
        // Windows writes a disabled field in its own gray, whatever color the window
        // gives; in the dark theme it could hardly be read.
        if (!IsWindowEnabled(child) && (message == WM_PAINT || message == WM_PRINTCLIENT || message == WM_ERASEBKGND)) {
            if (message == WM_PAINT) {
                PAINTSTRUCT paint;
                self.paint_disabled_field(child, BeginPaint(child, &paint));
                EndPaint(child, &paint);
            } else if (message == WM_PRINTCLIENT) {
                self.paint_disabled_field(child, reinterpret_cast<HDC>(wparam));
            }
            return message != WM_PAINT;
        }
        const bool number = id == kPixels || id == kInterval;
        if (number && message == WM_KEYDOWN && (wparam == VK_UP || wparam == VK_DOWN)) {
            const std::int64_t value = to_number(to_utf8(window_text(child))) + (wparam == VK_UP ? 1 : -1);
            const std::wstring text = std::to_wstring(std::clamp(value, id == kPixels ? kMinPixels : kMinIntervalSeconds,
                                                                 id == kPixels ? kMaxPixels : kMaxIntervalSeconds));
            SetWindowTextW(child, text.c_str());
            SendMessageW(child, EM_SETSEL, 0, -1);
            return 0;
        }
        return DefSubclassProc(child, message, wparam, lparam);
    }
    // A list.
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            self.paint_combo(child);
            return 0;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_UPDATEUISTATE:
            InvalidateRect(child, nullptr, FALSE);
            break;
    }
    return DefSubclassProc(child, message, wparam, lparam);
}

// The tab control keeps the selection and the keyboard; the window gives the place of
// each tab, as the design wants them.
LRESULT MainWindow::on_tabs(UINT message, WPARAM wparam, LPARAM lparam) {
    const HWND tabs = item(kTabs);
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            paint_tabs();
            return 0;
        case WM_NCHITTEST:  // the control lets clicks outside its own items through
            return HTCLIENT;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK: {
            const POINT at{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
            SetFocus(tabs);
            for (int i = 0; i < static_cast<int>(tab_rects_.size()); ++i) {
                if (PtInRect(&tab_rects_[static_cast<std::size_t>(i)], at)) select_page(i);
            }
            return 0;
        }
        case TCM_GETITEMRECT:
            if (wparam >= tab_rects_.size() || !lparam) return FALSE;
            *reinterpret_cast<RECT*>(lparam) = tab_rects_[wparam];
            return TRUE;
        case TCM_HITTEST: {
            auto& test = *reinterpret_cast<TCHITTESTINFO*>(lparam);
            for (int i = 0; i < static_cast<int>(tab_rects_.size()); ++i) {
                if (PtInRect(&tab_rects_[static_cast<std::size_t>(i)], test.pt)) {
                    test.flags = TCHT_ONITEM;
                    return i;
                }
            }
            test.flags = TCHT_NOWHERE;
            return -1;
        }
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_UPDATEUISTATE:
            InvalidateRect(tabs, nullptr, FALSE);
            break;
    }
    return DefSubclassProc(tabs, message, wparam, lparam);
}

// Layout, at the measures of the design (ADR 0022)

int MainWindow::text_width(const std::wstring& text, HFONT font) const {
    const HDC dc = GetDC(window_);
    const HGDIOBJ old = SelectObject(dc, font);
    RECT r{};
    DrawTextW(dc, text.c_str(), -1, &r, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
    ReleaseDC(window_, dc);
    return r.right;
}

// The width of a label, a check box or a button, to show its text.
int MainWindow::width_of(int id) const {
    const auto font = reinterpret_cast<HFONT>(SendMessageW(item(id), WM_GETFONT, 0, 0));
    const int text = text_width(window_text(item(id)), font);
    if (is_check(id)) return px(4 + 15 + 8) + text + px(4);  // room for the focus around the box
    if (is_type(id, WC_BUTTONW)) return text + px(id == kDonate ? 32 : 28);
    return text;
}

// The widest item, the space before it and the chevron.
int MainWindow::combo_width(int id, int least) const {
    int widest = 0;
    for (WPARAM i = 0; i < static_cast<WPARAM>(SendMessageW(item(id), CB_GETCOUNT, 0, 0)); ++i) {
        wchar_t text[64]{};
        SendMessageW(item(id), CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(text));
        widest = std::max(widest, text_width(text, font_.get()));
    }
    return std::max(px(least), widest + px(8 + 21));
}

void MainWindow::place(int id, RECT r) {
    const HWND control = item(id);
    if (is_type(id, WC_COMBOBOXW)) {
        // The item height sets the height of the closed list.
        SendMessageW(control, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), r.bottom - r.top - 6);
        SendMessageW(control, CB_SETITEMHEIGHT, 0, px(22));
    }
    if (is_type(id, WC_EDITW)) {
        // The window paints the frame; the field is only the line of text, in the middle.
        fields_.push_back({id, r});
        const int line = [&] {
            const HDC dc = GetDC(window_);
            const HGDIOBJ old = SelectObject(dc, font_.get());
            TEXTMETRICW metrics{};
            GetTextMetricsW(dc, &metrics);
            SelectObject(dc, old);
            ReleaseDC(window_, dc);
            return static_cast<int>(metrics.tmHeight);
        }();
        const int top = r.top + (r.bottom - r.top - line) / 2;
        r = {r.left + px(8) + 1, top, r.right - px(8) - 1, top + line};
    }
    SetWindowPos(control, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
}

// The tabs from x 6, 2 apart; the heart is 36 square.
void MainWindow::lay_out_tabs() {
    int x = px(6);
    for (std::size_t i = 0; i < tab_rects_.size(); ++i) {
        const int width = i == kSupportTab ? px(36) : text_width(to_wide(text(lang_, kTabTexts[i])), font_strong_.get()) + px(20);
        tab_rects_[i] = {x, 0, x + width, px(kTabsHeight)};
        x += width + px(2);
    }
}

void MainWindow::lay_out_status(int width) {
    const auto put = [&](int id, int left, int top, int bottom) {
        SetWindowPos(item(id), nullptr, px(left), px(top), width - 2 * px(left), px(bottom) - px(top), SWP_NOZORDER | SWP_NOACTIVATE);
    };
    put(kBadge, 12, 49, 129);
    put(kNextEvent, 16, 141, 197);
    put(kLog, 12, 209, 328);
}

void MainWindow::lay_out_schedule(int width) {
    const int left = px(25);
    const int start = std::max(px(40), width_of(kWorkStartLabel) + px(8));
    const int end = std::max(px(32), width_of(kWorkEndLabel) + px(8));
    const int save = width_of(kSaveSchedule);
    const auto group = [&](int title, int check, std::array<int, 4> ids, int top) {  // top of the title
        place(title, {px(14), px(top), width - px(14), px(top + 18)});
        const int card = top + 24;
        cards_.push_back({static_cast<int>(Page::schedule), {px(12), px(card), width - px(12), px(card + 67)}});
        dividers_.push_back({static_cast<int>(Page::schedule), {left, px(card + 33), width - left, px(card + 33) + 1}});
        place(check, {px(21), px(card + 5), std::min(px(21) + width_of(check), width - left), px(card + 29)});
        const int row = card + 34;
        int x = left;
        for (int i = 0; i < 4; i += 2) {
            const int column = i == 0 ? start : end;
            place(ids[static_cast<std::size_t>(i)], {x, px(row), x + width_of(ids[static_cast<std::size_t>(i)]), px(row + 32)});
            place(ids[static_cast<std::size_t>(i) + 1], {x + column, px(row + 3), x + column + px(64), px(row + 29)});
            x += column + px(64 + 24);
        }
    };
    group(kWorkTitle, kScheduleOn, {kWorkStartLabel, kWorkStart, kWorkEndLabel, kWorkEnd}, 49);
    group(kLunchTitle, kLunchOn, {kLunchStartLabel, kLunchStart, kLunchEndLabel, kLunchEnd}, 150);
    const RECT button{width - px(12) - save, px(251), width - px(12), px(281)};
    place(kSaveSchedule, button);
    place(kScheduleMessage, {px(12), button.top - px(10), button.left - px(12), button.bottom + px(10)});
}

void MainWindow::lay_out_settings(int width) {
    const int left = px(25);
    const int right = width - px(25);
    const int gap = px(10);  // the least between the left and the right of a row
    const int key = combo_width(kKey, 96);
    const int language = px(150);  // "Português (Brasil)" and the chevron (ADR 0023)
    int theme = combo_width(kTheme, 96);
    const int save = width_of(kSaveSettings);
    const auto card = [&](int title, int top, int bottom) {  // the top of the title, the bottom of the card
        place(title, {px(14), px(top), width - px(14), px(top + 18)});
        cards_.push_back({static_cast<int>(Page::settings), {px(12), px(top + 24), width - px(12), px(bottom)}});
        dividers_.push_back({static_cast<int>(Page::settings), {left, px(top + 57), right, px(top + 57) + 1}});
    };
    // Two labels with their fields in a row share what the fields leave; the longer
    // one gives way first.
    const auto share = [&](int a, int b, int room) -> std::pair<int, int> {
        if (a + b <= room) return {a, b};
        if (a <= room / 2) return {a, room - a};
        if (b <= room / 2) return {room - b, b};
        return {room / 2, room - room / 2};
    };
    // A label and its field from the left, or from the right.
    const auto from_left = [&](int label, int label_width, int field, int field_width, int row) {
        const int x = left + label_width;
        place(label, {left, px(row), x, px(row + 32)});
        place(field, {x + px(8), px(row + 3), x + px(8) + field_width, px(row + 29)});
    };
    const auto from_right = [&](int label, int label_width, int field, int field_width, int row) {
        const int x = right - field_width - px(8);
        place(label, {x - label_width, px(row), x, px(row + 32)});
        place(field, {right - field_width, px(row + 3), right, px(row + 29)});
    };
    const auto row = [&](int label_a, int field_a, int width_a, int label_b, int field_b, int& width_b, int top) {
        // The list at the right gives way first, down to its least.
        const int labels = width_of(label_a) + width_of(label_b);
        const int over = labels - (right - left - width_a - width_b - 2 * px(8) - gap);
        if (over > 0 && is_type(field_b, WC_COMBOBOXW)) width_b = std::max(px(96), width_b - over);
        const int room = right - left - width_a - width_b - 2 * px(8) - gap;
        const auto [a, b] = share(width_of(label_a), width_of(label_b), room);
        from_left(label_a, a, field_a, width_a, top);
        from_right(label_b, b, field_b, width_b, top);
    };
    card(kMouseTitle, 49, 140);
    int number = px(52);
    row(kPixelsLabel, kPixels, px(52), kIntervalLabel, kInterval, number, 74);
    const auto [check, key_label] = share(width_of(kKeyOn), width_of(kKeyLabel), right - px(21) - key - px(8) - gap);
    place(kKeyOn, {px(21), px(111), px(21) + check, px(135)});
    from_right(kKeyLabel, key_label, kKey, key, 107);
    card(kLanguageTitle, 150, 289);
    row(kLanguageLabel, kLanguage, language, kThemeLabel, kTheme, theme, 175);
    int top = 212;
    for (const int id : {kMinimize, kAutostart, kStartActive}) {
        place(id, {px(21), px(top), std::min(px(21) + width_of(id), right), px(top + 24)});
        top += 24;
    }
    const RECT button{width - px(12) - save, px(299), width - px(12), px(329)};
    place(kSaveSettings, button);
    place(kSettingsMessage, {px(12), button.top - px(10), button.left - px(12), button.bottom + px(10)});
}

// Places the words of the Support tab in lines of the given width, centered. Words
// joined without a space, as a period after the link, stay on one line; text without
// spaces, as Chinese, breaks anywhere but in the link. Returns the number of lines.
int MainWindow::wrap_support(int width) {
    const LinkedText support = split_link(text(lang_, "support.body"));
    struct Piece {
        std::wstring text;
        bool link, space_before;
    };
    std::vector<std::vector<Piece>> units;  // what goes between two spaces
    const auto add = [&](const Piece& piece) {
        if (piece.space_before || units.empty()) units.emplace_back();
        units.back().push_back(piece);
    };
    // The words of a part; the first has a space before it if the part begins with one.
    const auto add_words = [&](const std::string& part) {
        bool space = !part.empty() && part.front() == ' ';
        std::wstring word;
        for (const wchar_t c : to_wide(part) + L" ") {
            if (c != L' ') {
                word += c;
                continue;
            }
            if (!word.empty()) add({word, false, space});
            word.clear();
            space = true;
        }
    };
    add_words(support.before);
    if (!support.link.empty()) add({to_wide(support.link), true, !support.before.empty() && support.before.back() == ' '});
    add_words(support.after);

    const int space = text_width(L"\u00a0", font_.get());
    const auto width_of_piece = [&](const Piece& p) { return text_width(p.text, p.link ? font_link_.get() : font_.get()); };
    struct Line {
        std::vector<std::pair<Piece, int>> pieces;  // with their x
        int width = 0;
    };
    std::vector<Line> lines(1);
    const auto put = [&](const Piece& piece, bool may_break, bool spaced) {
        const int w = width_of_piece(piece);
        Line* line = &lines.back();
        const int extra = line->pieces.empty() || !spaced ? 0 : space;
        if (may_break && !line->pieces.empty() && line->width + extra + w > width) {
            lines.emplace_back();
            line = &lines.back();
        }
        const int at = line->width + (line->pieces.empty() || !spaced ? 0 : space);
        line->pieces.emplace_back(piece, at);
        line->width = at + w;
    };
    for (const auto& unit : units) {
        int unit_width = 0;
        for (const Piece& p : unit) unit_width += width_of_piece(p);
        if (unit_width <= width) {
            for (std::size_t i = 0; i < unit.size(); ++i) put(unit[i], i == 0, unit[i].space_before);
            continue;
        }
        // Too long for one line: a break after any letter, but not in the link.
        bool spaced = unit.front().space_before;
        for (const Piece& p : unit) {
            if (p.link) {
                put(p, true, spaced);
                spaced = false;
                continue;
            }
            for (const wchar_t c : p.text) {
                put({std::wstring(1, c), false, false}, true, spaced);
                spaced = false;
            }
        }
    }
    words_.clear();
    const int line_height = px(19);
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const int offset = (width - lines[i].width) / 2;
        const int top = static_cast<int>(i) * line_height;
        for (const auto& [piece, x] : lines[i].pieces) {
            words_.push_back({piece.text, {offset + x, top, offset + x + width_of_piece(piece), top + line_height}, piece.link});
        }
    }
    return static_cast<int>(lines.size());
}

void MainWindow::lay_out_support(int width) {
    const int body = px(270);
    const int lines = wrap_support(body);
    const int body_height = lines * px(19);
    const int block = px(44 + 12 + 20 + 12) + body_height + px(16 + 32);
    constexpr int kCardTop = 280;  // the notice of new versions, 48 high (ADR 0027)
    const int bottom = offers_update_notice() ? kCardTop - 12 : kHeight;
    const int top = px(kTabsHeight + 1) + (px(bottom - kTabsHeight - 1) - block) / 2;
    const int middle = width / 2;
    heart_ = {middle - px(22), top, middle + px(22), top + px(44)};
    place(kSupportTitle, {px(20), top + px(54), width - px(20), top + px(78)});  // the text at 56..76
    const RECT text{middle - body / 2, top + px(88), middle - body / 2 + body, top + px(88) + body_height};
    place(kSupportBody, text);
    RECT link{};
    for (const Word& word : words_) {
        if (word.link) UnionRect(&link, &link, &word.rect);
    }
    OffsetRect(&link, text.left, text.top);
    place(kSupportLink, link);
    const int donate = width_of(kDonate);
    place(kDonate, {middle - donate / 2, text.bottom + px(16), middle - donate / 2 + donate, text.bottom + px(48)});
    // 4 more on each side of the card, for the focus around it.
    place(kUpdateCheck, {px(12) - px(4), px(kCardTop) - px(4), width - px(12) + px(4), px(kCardTop + 48) + px(4)});
}

void MainWindow::lay_out() {
    const int width = px(kWidth);
    lay_out_tabs();
    cards_.clear();
    dividers_.clear();
    fields_.clear();
    lay_out_status(width);
    lay_out_schedule(width);
    lay_out_settings(width);
    lay_out_support(width);
    show_cut_texts();
    const int toggle = px(kToggle);
    SetWindowPos(item(kTabs), nullptr, 0, 0, width - toggle - px(4), px(kTabsHeight), SWP_NOZORDER | SWP_NOACTIVATE);
    // The tab control keeps small tabs of its own, so that it never shows arrows.
    TabCtrl_SetItemSize(item(kTabs), px(20), px(kTabsHeight));
    SetWindowPos(item(kThemeToggle), nullptr, width - toggle - px(4), 0, toggle, toggle, SWP_NOZORDER | SWP_NOACTIVATE);

    // Everything goes under the title bar.
    if (const int top = caption()) {
        for (const Spec& spec : kSpecs) {
            RECT r;
            GetWindowRect(item(spec.id), &r);
            MapWindowPoints(nullptr, window_, reinterpret_cast<POINT*>(&r), 2);
            SetWindowPos(item(spec.id), nullptr, r.left, r.top + top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        for (auto* frames : {&cards_, &dividers_, &fields_}) {
            for (Frame& frame : *frames) OffsetRect(&frame.rect, 0, top);
        }
        OffsetRect(&heart_, 0, top);
    }
    // Without the title bar of the system, only its bottom border is left.
    const int height = px(kHeight) + caption();
    const RECT frame = window_frame(window_, {width, height}, dpi_);
    const int outside = own_caption_ ? frame.bottom : frame.bottom - frame.top;
    SetWindowPos(window_, nullptr, 0, 0, frame.right - frame.left, outside, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

// A label or a check box cut by its ellipsis shows its whole text in a tooltip. The one
// of the notice of new versions is always there, and explains it (ADR 0027).
void MainWindow::show_cut_texts() {
    for (const Spec& spec : kSpecs) {
        const int id = spec.id;
        if (!is_label(id) && !is_check(id)) continue;
        const HWND control = item(id);
        TTTOOLINFOW tool{.cbSize = sizeof tool, .uFlags = TTF_IDISHWND | TTF_SUBCLASS, .hwnd = window_,
                         .uId = reinterpret_cast<UINT_PTR>(control)};
        SendMessageW(tooltips_, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
        RECT r;
        GetWindowRect(control, &r);
        const bool explained = id == kUpdateCheck;
        if (!explained && width_of(id) <= r.right - r.left) continue;
        std::wstring words = explained ? to_wide(text(lang_, "support.updates.tooltip")) : window_text(control);
        tool.lpszText = words.data();
        SendMessageW(tooltips_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
    }
}

// Painting

bool MainWindow::shows_focus(HWND control) const {
    return GetFocus() == control && !(SendMessageW(control, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
}

LRESULT MainWindow::color_text(HDC dc, int id) const {
    if (!is_control(id)) return reinterpret_cast<LRESULT>(background_.get());
    const bool edit = is_type(id, WC_EDITW);
    COLORREF color = theme_.text;
    if (is_title(id) || is_dim_label(id)) color = theme_.text_dim;
    if (is_dim_label(id) && !IsWindowEnabled(item(id + 1))) color = theme_.text_dim;
    if (edit && !IsWindowEnabled(item(id))) color = theme_.text_dim;
    SetTextColor(dc, color);
    SetBkColor(dc, edit ? theme_.field : is_on_card(id) ? theme_.card : theme_.background);
    return reinterpret_cast<LRESULT>((edit ? field_ : is_on_card(id) ? card_ : background_).get());
}

void MainWindow::paint() {
    PAINTSTRUCT paint;
    const HDC dc = BeginPaint(window_, &paint);
    RECT client;
    GetClientRect(window_, &client);
    {
        Canvas canvas(dc, client);
        const bool contrast = theme_.high_contrast;
        canvas.fill(client, theme_.background);
        const int top = caption();
        canvas.fill({0, top + px(kTabsHeight), client.right, top + px(kTabsHeight) + 1}, theme_.border);  // under the tabs
        if (top) paint_caption(canvas);
        const int current = static_cast<int>(page());
        for (const Frame& card : cards_) {
            if (card.id == current) canvas.box(card.rect, contrast ? 0 : px(8), theme_.card, theme_.border);
        }
        for (const Frame& line : dividers_) {
            if (line.id == current) canvas.fill(line.rect, theme_.divider);
        }
        for (const Frame& field : fields_) {
            if (page_of(field.id) != page()) continue;
            const HWND control = item(field.id);
            const bool focused = GetFocus() == control;
            const COLORREF border = focused ? theme_.focus : IsWindowEnabled(control) ? theme_.field_border : theme_.divider;
            canvas.box(field.rect, contrast ? 0 : px(4), theme_.field, border, focused ? px(2) : 1);
        }
        if (page() == Page::support) {
            const float s = scale();
            const float x = static_cast<float>(heart_.left + heart_.right) / 2;
            const float y = static_cast<float>(heart_.top + heart_.bottom) / 2;
            canvas.disk(x, y, 22 * s, theme_.soft);
            const std::vector<float> shape = heart(x - 10 * s, y - 10 * s, 20 * s);
            canvas.shape(shape, theme_.soft_text);
        }
    }
    EndPaint(window_, &paint);
}

// The icon, the name and the version, where the title of the system would be. The rest
// of the band is black, which lets the frame show, with its buttons (ADR 0023).
void MainWindow::paint_caption(Canvas& canvas) const {
    const int top = caption();
    const RECT band{0, 0, canvas.bounds().right, top};
    canvas.fill(band, RGB(0, 0, 0));
    const bool active = GetActiveWindow() == window_ || !IsWindowVisible(window_);
    const COLORREF name_color = active ? theme_.text : theme_.text_dim;
    const int icon = px(16);
    const int name_left = px(34);
    const std::wstring name = L"OpenAlive";
    const int name_right = name_left + text_width(name, font_caption_.get());
    const std::wstring version = OA_VERSION_WSTR;
    const int badge_left = name_right + px(8);
    const RECT badge{badge_left, (top - px(16)) / 2, badge_left + text_width(version, font_version_.get()) + 2 * px(6),
                     (top - px(16)) / 2 + px(16)};
    const RECT solid{0, 0, badge.right + px(8), top};
    canvas.fill(solid, theme_.background);
    if (small_icon_) DrawIconEx(canvas.dc(), px(10), (top - icon) / 2, small_icon_.get(), icon, icon, 0, nullptr, DI_NORMAL);
    canvas.text(name, {name_left, 0, name_right, top}, font_caption_.get(), name_color, DT_LEFT);
    canvas.round_rect(badge, px(4), theme_.badge);
    canvas.text(version, badge, font_version_.get(), theme_.badge_text, DT_CENTER);
    canvas.opaque(solid);
}

void MainWindow::paint_tabs() const {
    const HWND tabs = item(kTabs);
    PAINTSTRUCT paint;
    const HDC dc = BeginPaint(tabs, &paint);
    RECT client;
    GetClientRect(tabs, &client);
    {
        Canvas canvas(dc, client);
        canvas.fill(client, theme_.background);
        const int selected = TabCtrl_GetCurSel(tabs);
        const float s = scale();
        for (int i = 0; i < static_cast<int>(tab_rects_.size()); ++i) {
            RECT r = tab_rects_[static_cast<std::size_t>(i)];
            const bool on = i == selected;
            const COLORREF color = on ? theme_.text : theme_.text_dim;
            if (i == kSupportTab) {
                const float x = static_cast<float>(r.left + r.right) / 2 - 7 * s;
                const float y = static_cast<float>(r.top + r.bottom) / 2 - 7 * s;
                std::vector<float> shape = heart(x, y, 14 * s);
                if (on) canvas.shape(shape, color);
                shape.insert(shape.end(), {shape[0], shape[1]});
                canvas.line(shape, 1.4f * s, color);
            } else {
                canvas.text(to_wide(text(lang_, kTabTexts[i])), r, (on ? font_strong_ : font_).get(), color, DT_CENTER);
            }
            if (!on) continue;
            // 16 by 3, rounded only at the top: the rest falls below the canvas. The
            // color of the status, so that it shows on every tab.
            const int middle = (r.left + r.right) / 2;
            const COLORREF mark = theme_.high_contrast ? theme_.text : tone().mark;
            canvas.round_rect({middle - px(8), client.bottom - px(3), middle + px(8), client.bottom + px(3)}, px(3), mark);
            if (shows_focus(tabs)) {
                InflateRect(&r, -px(2), -px(6));
                SetTextColor(canvas.dc(), theme_.text);
                SetBkColor(canvas.dc(), theme_.background);
                DrawFocusRect(canvas.dc(), &r);
            }
        }
    }
    EndPaint(tabs, &paint);
}

LRESULT MainWindow::paint_button(const NMCUSTOMDRAW& draw) const {
    if (draw.dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
    const int id = static_cast<int>(draw.hdr.idFrom);
    const HWND control = draw.hdr.hwndFrom;
    RECT client;
    GetClientRect(control, &client);
    Canvas canvas(draw.hdc, client);
    canvas.fill(client, is_on_card(id) ? theme_.card : theme_.background);
    if (id == kBadge) {
        paint_status(canvas, draw);
        return CDRF_SKIPDEFAULT;
    }
    if (id == kUpdateCheck) {
        paint_update_card(canvas, draw);
        return CDRF_SKIPDEFAULT;
    }
    if (is_check(id)) {
        paint_check(canvas, draw);
        return CDRF_SKIPDEFAULT;
    }
    const std::wstring label = window_text(control);
    if (id == kSupportLink) {
        canvas.text(label, client, font_link_.get(), theme_.link, DT_LEFT);
        if (shows_focus(control)) canvas.frame(client, 0, theme_.focus, 1);
        return CDRF_SKIPDEFAULT;
    }

    // A primary button.
    const bool contrast = theme_.high_contrast;
    const COLORREF fill = draw.uItemState & CDIS_SELECTED ? theme_.primary_pressed
                          : draw.uItemState & CDIS_HOT    ? theme_.primary_hover
                                                          : theme_.primary;
    if (contrast)
        canvas.box(client, 0, fill, theme_.primary_text);
    else
        canvas.round_rect(client, px(6), fill);
    canvas.text(label, client, font_strong_.get(), theme_.primary_text, DT_CENTER);
    if (shows_focus(control)) {
        RECT r = client;
        InflateRect(&r, -px(2), -px(2));
        canvas.frame(r, contrast ? 0 : px(4), mix(fill, theme_.primary_text, 0.7f), px(2));
    }
    return CDRF_SKIPDEFAULT;
}

// A button in the color of the status, with a switch that only shows it (ADR 0022).
// Orange is a soft gradient (ADR 0023).
void MainWindow::paint_status(Canvas& canvas, const NMCUSTOMDRAW& draw) const {
    const RECT all = canvas.bounds();
    const ToneColors& c = tone();
    const bool contrast = theme_.high_contrast;
    const bool pressed = draw.uItemState & CDIS_SELECTED;
    const bool hot = draw.uItemState & CDIS_HOT;
    const COLORREF fill = pressed ? c.pressed : hot ? c.hover : c.fill;
    const COLORREF fill_end = pressed ? c.pressed_end : hot ? c.hover_end : c.fill_end;
    canvas.fill(all, theme_.background);
    if (contrast)
        canvas.box(all, 0, fill, c.text);
    else
        canvas.gradient(all, px(8), fill, fill_end);

    const float s = scale();
    const bool on = status_ != Status::manual_off;
    paint_glyph(canvas, glyph_of(status_, settings_, minute_), c.text);

    const int knob_right = all.right - px(18);
    SetTextCharacterExtra(canvas.dc(), px(1));
    canvas.text(upper(window_text(draw.hdr.hwndFrom)), {px(62), px(26), knob_right - px(44 + 12), px(54)}, font_toggle_.get(), c.text,
                DT_LEFT);
    SetTextCharacterExtra(canvas.dc(), 0);

    // The track 44 by 24, and the knob of 18 at the right when on.
    const RECT track{knob_right - px(44), px(28), knob_right, px(52)};
    if (contrast)
        canvas.box(track, 0, fill, c.text);
    else
        canvas.round_rect(track, px(12), c.track);
    const float knob_x = static_cast<float>(on ? track.right - px(12) : track.left + px(12));
    canvas.disk(knob_x, 40 * s, 9 * s, contrast ? c.text : RGB(255, 255, 255));

    if (shows_focus(draw.hdr.hwndFrom)) {
        RECT r = all;
        InflateRect(&r, -px(2), -px(2));
        canvas.frame(r, contrast ? 0 : px(6), mix(fill, c.text, 0.7f), px(2));
    }
}

// In the coordinates of the button at 96 dpi: the pulse and the line in the middle, and
// the sun on the horizon a little lower, under its arrow (ADR 0023).
void MainWindow::paint_glyph(Canvas& canvas, Glyph glyph, COLORREF color) const {
    const float s = scale();
    const auto scaled = [&](std::initializer_list<float> points) {
        std::vector<float> out(points);
        for (float& v : out) v *= s;
        return out;
    };
    switch (glyph) {
        case Glyph::pulse:
            canvas.line(scaled({19, 40, 26, 40, 29, 33, 33, 47, 36, 37, 38, 40, 47, 40}), 2 * s, color);
            return;
        case Glyph::flat:
            canvas.line(scaled({19, 40, 47, 40}), 2 * s, color);
            return;
        case Glyph::sunset:
        case Glyph::sunrise:
            break;
    }
    // Half a disk of 5.5 over the horizon.
    std::vector<float> sun;
    for (int i = 0; i <= 16; ++i) {
        const double angle = std::numbers::pi * (1 + i / 16.0);
        sun.push_back((33 + 5.5f * static_cast<float>(std::cos(angle))) * s);
        sun.push_back((46 + 5.5f * static_cast<float>(std::sin(angle))) * s);
    }
    canvas.shape(sun, RGB(0xFF, 0xF3, 0xD6));
    canvas.line(sun, 1.4f * s, color);
    canvas.line(scaled({20, 46.5f, 46, 46.5f}), 2 * s, color);
    if (glyph == Glyph::sunset) {
        canvas.line(scaled({33, 31.5f, 33, 37.5f}), 1.8f * s, color);
        canvas.line(scaled({30, 35, 33, 38, 36, 35}), 1.8f * s, color);
    } else {
        canvas.line(scaled({33, 38, 33, 32}), 1.8f * s, color);
        canvas.line(scaled({30, 34.5f, 33, 31.5f, 36, 34.5f}), 1.8f * s, color);
    }
}

// The box at x 4, 15 square, and the label 8 after it.
void MainWindow::paint_check(Canvas& canvas, const NMCUSTOMDRAW& draw) const {
    const RECT all = canvas.bounds();
    const HWND control = draw.hdr.hwndFrom;
    const bool contrast = theme_.high_contrast;
    const bool disabled = !IsWindowEnabled(control);
    const bool checked = SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const int size = px(15);
    const int top = (all.bottom - size) / 2;
    const RECT box{px(4), top, px(4) + size, top + size};
    const int corner = contrast ? 0 : px(3);
    if (checked) {
        const COLORREF fill = disabled ? theme_.field_border : theme_.primary;
        canvas.round_rect(box, corner, fill);
        if (contrast) canvas.box(box, 0, fill, theme_.text);
        const float s = scale();
        const float x = static_cast<float>(box.left), y = static_cast<float>(box.top);
        const float check[] = {x + 3.5f * s, y + 7.5f * s, x + 6.5f * s, y + 10.5f * s, x + 11.5f * s, y + 4.5f * s};
        canvas.line(check, 1.6f * s, theme_.primary_text);
    } else {
        canvas.box(box, corner, theme_.field, disabled ? theme_.divider : theme_.field_border);
    }
    const RECT label{box.right + px(8), 0, all.right, all.bottom};
    canvas.text(window_text(control), label, font_.get(), disabled ? theme_.text_dim : theme_.text, DT_LEFT);
    if (shows_focus(control)) canvas.frame(all, contrast ? 0 : px(4), theme_.focus, px(2));
}

// A card with a bell, the text and a switch, all of it one check box (ADR 0027). The
// focus goes around the card, in the 4 pixels that the control adds to it.
void MainWindow::paint_update_card(Canvas& canvas, const NMCUSTOMDRAW& draw) const {
    const RECT all = canvas.bounds();
    const HWND control = draw.hdr.hwndFrom;
    const bool contrast = theme_.high_contrast;
    const float s = scale();
    RECT card = all;
    InflateRect(&card, -px(4), -px(4));
    canvas.box(card, contrast ? 0 : px(8), theme_.card, draw.uItemState & CDIS_HOT ? theme_.field_border : theme_.border);

    const float middle = static_cast<float>(card.top + card.bottom) / 2;
    const float bell_x = static_cast<float>(card.left) + 27 * s;
    canvas.disk(bell_x, middle, 14 * s, theme_.soft);
    const Bell lines = bell(bell_x - 8 * s, middle - 8 * s, 16 * s);
    canvas.line(lines.body, 1.4f * s, theme_.soft_text);
    canvas.line(lines.clapper, 1.4f * s, theme_.soft_text);

    // The track 36 by 20, and the knob of 14 at the right when on.
    const bool on = SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const int track_top = (card.top + card.bottom - px(20)) / 2;
    const RECT track{card.right - px(13 + 36), track_top, card.right - px(13), track_top + px(20)};
    canvas.text(window_text(control), {card.left + px(53), card.top, track.left - px(12), card.bottom}, font_strong_.get(), theme_.text,
                DT_LEFT);
    if (contrast)
        canvas.box(track, 0, on ? theme_.text : theme_.switch_off, theme_.text);
    else
        canvas.round_rect(track, px(10), on ? theme_.primary : theme_.switch_off);
    const COLORREF knob = !on ? theme_.switch_off_knob : contrast ? theme_.card : theme_.primary_text;
    canvas.disk(static_cast<float>(on ? track.right - px(10) : track.left + px(10)), middle, 7 * s, knob);

    if (shows_focus(control)) canvas.frame(all, contrast ? 0 : px(12), theme_.focus, px(2));
}

void MainWindow::paint_combo(HWND combo) const {
    PAINTSTRUCT paint;
    const HDC dc = BeginPaint(combo, &paint);
    RECT client;
    GetClientRect(combo, &client);
    {
        Canvas canvas(dc, client);
        canvas.fill(client, theme_.card);
        const bool focused = GetFocus() == combo;
        const bool enabled = IsWindowEnabled(combo);
        const COLORREF border = focused ? theme_.focus : enabled ? theme_.field_border : theme_.divider;
        canvas.box(client, theme_.high_contrast ? 0 : px(4), theme_.field, border, focused ? px(2) : 1);
        const COLORREF color = enabled ? theme_.text : theme_.text_dim;
        RECT r{px(8), 0, client.right - px(21), client.bottom};
        canvas.text(window_text(combo), r, font_.get(), color, DT_LEFT);
        // A chevron of 10 by 10, 9 from the right.
        const float s = scale();
        const float x = static_cast<float>(client.right) - 19 * s;
        const float y = static_cast<float>(client.bottom) / 2 - 5 * s;
        const float chevron[] = {x + 1.5f * s, y + 3.5f * s, x + 5 * s, y + 7 * s, x + 8.5f * s, y + 3.5f * s};
        canvas.line(chevron, 1.3f * s, theme_.text_dim);
    }
    EndPaint(combo, &paint);
}

void MainWindow::paint_disabled_field(HWND field, HDC dc) const {
    RECT client;
    GetClientRect(field, &client);
    Canvas canvas(dc, client);
    canvas.fill(client, theme_.field);
    client.left += LOWORD(SendMessageW(field, EM_GETMARGINS, 0, 0));
    canvas.text(window_text(field), client, font_.get(), theme_.text_dim, DT_LEFT);
}

void MainWindow::paint_list_item(const DRAWITEMSTRUCT& draw) const {
    if (draw.itemID == static_cast<UINT>(-1)) return;
    wchar_t text[64]{};
    SendMessageW(draw.hwndItem, CB_GETLBTEXT, draw.itemID, reinterpret_cast<LPARAM>(text));
    const bool selected = draw.itemState & ODS_SELECTED;
    Canvas canvas(draw.hDC, draw.rcItem);
    RECT r = canvas.bounds();
    canvas.fill(r, selected ? theme_.primary : theme_.field);
    r.left += px(8);
    canvas.text(text, r, font_.get(), selected ? theme_.primary_text : theme_.text, DT_LEFT);
}

// The Status tab (ADR 0022). Measures from the design, at 96 dpi, from the corner of
// each control.

void MainWindow::paint_event(const DRAWITEMSTRUCT& draw) const {
    Canvas canvas(draw.hDC, draw.rcItem);
    const RECT all = canvas.bounds();
    const bool contrast = theme_.high_contrast;
    const ToneColors& c = tone();
    canvas.fill(all, theme_.background);

    // "Next event" and its value, and the time left at the right.
    const EventView view = event_view(lang_, event_);
    int value_right = all.right;
    if (!view.chip.empty()) {
        const std::wstring chip = to_wide(view.chip);
        const RECT r{all.right - text_width(chip, font_chip_.get()) - px(16), 0, all.right, px(20)};
        canvas.box(r, contrast ? 0 : px(10), c.chip, contrast ? theme_.border : c.chip);
        canvas.text(chip, r, font_chip_.get(), c.chip_text, DT_CENTER);
        value_right = r.left - px(12);
    }
    const std::wstring label = to_wide(std::string(text(lang_, "status.next_title")) + " ");
    canvas.text(label, {0, 0, value_right, px(20)}, font_.get(), theme_.text_dim, DT_LEFT);
    const int value_left = std::min<int>(text_width(label, font_.get()), value_right);
    canvas.text(to_wide(view.title), {value_left, 0, value_right, px(20)}, font_strong_.get(), theme_.text, DT_LEFT);

    // The bar of the work hours, 6 high at y 28.
    const int top = px(28);
    const int bottom = px(34);
    if (const std::optional<DayBar> bar = day_bar(settings_, minute_)) {
        const int corner = contrast ? 0 : px(3);
        const auto at = [&](double fraction) { return static_cast<int>(std::lround(all.right * fraction)); };
        canvas.box({0, top, all.right, bottom}, corner, theme_.track, contrast ? theme_.border : theme_.track);
        const int done = at(bar->progress);
        if (done > 0) canvas.gradient({0, top, done, bottom}, std::min(corner, done / 2), c.bar, mix(c.bar, c.bar_end, static_cast<float>(bar->progress)));
        if (bar->lunch) {
            const int from = at(bar->lunch->first);
            const int to = at(bar->lunch->second);
            canvas.stripes({from, top, std::min(to, done), bottom}, c.hatch, px(5), px(2));  // the part gone
            canvas.stripes({std::max(from, done), top, to, bottom}, c.bar, px(5), px(2));   // still to come
        }
        if (bar->now) {
            const int x = at(*bar->now);
            canvas.fill({std::max(x - px(1), 0), px(24), std::min<int>(x + px(1), all.right), px(38)}, theme_.text);
        }
    }

    // The legend, at y 42..56.
    if (!settings_.schedule_enabled) return;
    RECT r{0, px(42), all.right, px(56)};
    const auto entry = [&](const std::wstring& name, bool striped) {
        const RECT swatch{r.left, px(44), r.left + px(9), px(53)};
        canvas.gradient(swatch, contrast ? 0 : px(2), c.bar, c.bar_end);
        if (striped) canvas.stripes(swatch, c.hatch, px(5), px(2));
        r.left = swatch.right + px(5);
        canvas.text(name, r, font_small_.get(), theme_.text_dim, DT_LEFT);
        r.left += text_width(name, font_small_.get()) + px(14);
    };
    entry(to_wide(legend(lang_, "sched.label_work", settings_.work_start, settings_.work_end)), false);
    if (settings_.lunch_enabled) entry(to_wide(legend(lang_, "sched.label_lunch", settings_.lunch_start, settings_.lunch_end)), true);
}

void MainWindow::paint_toggle(const DRAWITEMSTRUCT& draw) const {
    Canvas canvas(draw.hDC, draw.rcItem);
    const RECT all = canvas.bounds();
    const COLORREF back = draw.itemState & ODS_SELECTED ? theme_.border : theme_.background;
    canvas.fill(all, back);
    // A circle half filled: the sign of light and dark.
    const COLORREF color = theme_.text_dim;
    const float s = scale();
    const float x = static_cast<float>(all.right) / 2;
    const float y = static_cast<float>(all.bottom) / 2;
    const float stroke = 1.4f * s;
    canvas.disk(x, y, 6 * s + stroke / 2, color);
    canvas.disk(x, y, 6 * s - stroke / 2, back);
    canvas.disk(x, y, 6 * s - stroke / 2, color, 1, true);
    if ((draw.itemState & ODS_FOCUS) && !(draw.itemState & ODS_NOFOCUSRECT)) {
        RECT r = all;
        InflateRect(&r, -px(6), -px(6));
        canvas.frame(r, px(4), theme_.focus, px(2));
    }
}

// Four lines from the bottom, as in a terminal: the prompt last, the newest entry above
// the next event, and the older ones above it.
void MainWindow::paint_log(const DRAWITEMSTRUCT& draw) const {
    Canvas canvas(draw.hDC, draw.rcItem);
    const RECT all = canvas.bounds();
    const ConsoleColors& c = theme_.console;
    const COLORREF accent = tone().accent;
    canvas.fill(all, theme_.background);
    canvas.box(all, theme_.high_contrast ? 0 : px(8), c.background, c.border);
    const int left = px(13);
    SetTextCharacterExtra(canvas.dc(), px(1));
    canvas.text(to_wide(text(lang_, "status.console")), {left, px(1), all.right - px(13), px(25)}, font_console_title_.get(), c.label, DT_LEFT);
    SetTextCharacterExtra(canvas.dc(), 0);
    canvas.fill({1, px(25), all.right - 1, px(25) + 1}, c.rule);

    const int entries = left + text_width(L"[00:00:00]", font_log_.get()) + px(10);
    const int symbols = left + text_width(L"$", font_log_.get()) + px(10);
    const auto write = [&](int index, const std::wstring& first, COLORREF first_color, int column, const std::wstring& second,
                           COLORREF second_color) {
        const RECT r = log_row(index);
        canvas.text(first, {r.left, r.top, column, r.bottom}, font_log_.get(), first_color, DT_LEFT);
        canvas.text(second, {column, r.top, r.right, r.bottom}, font_log_.get(), second_color, DT_LEFT);
    };
    const auto block = [&](int x, int row, COLORREF color) {
        const int top = log_row(row).top + (px(20) - px(13)) / 2;
        canvas.fill({x, top, x + px(7), top + px(13)}, color);
    };
    if (!log_.current().empty()) {
        const RECT r = log_row(1);
        canvas.fill({1, r.top, all.right - 1, r.bottom}, c.row);
        const LogLine current = split_log(log_.current());
        std::wstring message = to_wide(current.message);
        // While it is typed, the cursor follows the last letter, solid (ADR 0023).
        if (typing_) message.resize(std::min(typed_, message.size()));
        write(1, to_wide(current.time), c.time, entries, message, accent);
        if (typing_) block(entries + text_width(message, font_log_.get()), 1, accent);
        const LogLine previous = split_log(log_.previous());
        write(0, to_wide(previous.time), c.time, entries, to_wide(previous.message), c.text);
    }
    write(2, L"\u2192", accent, symbols, to_wide(next_event_), c.muted);
    write(3, L"$", c.time, symbols, L"", c.text);
    if (!typing_) {
        canvas.fill(prompt_cursor(), cursor_color());
    }
}

void MainWindow::paint_title(const DRAWITEMSTRUCT& draw) const {
    Canvas canvas(draw.hDC, draw.rcItem);
    canvas.fill(canvas.bounds(), theme_.background);
    SetTextCharacterExtra(canvas.dc(), px(1));  // about 0.06 em
    canvas.text(upper(window_text(draw.hwndItem)), canvas.bounds(), font_group_.get(), theme_.text_dim, DT_LEFT);
    SetTextCharacterExtra(canvas.dc(), 0);
}

// Up to three lines, in the middle of the height of the button beside it.
void MainWindow::paint_message(const DRAWITEMSTRUCT& draw) const {
    Canvas canvas(draw.hDC, draw.rcItem);
    RECT all = canvas.bounds();
    canvas.fill(all, theme_.background);
    const bool ok = draw.CtlID == kScheduleMessage ? schedule_message_ok_ : settings_message_ok_;
    const std::wstring message = window_text(draw.hwndItem);
    const HGDIOBJ old = SelectObject(canvas.dc(), font_message_.get());
    RECT needed{0, 0, all.right, 0};
    DrawTextW(canvas.dc(), message.c_str(), -1, &needed, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    all.top = std::max<LONG>(0, (all.bottom - needed.bottom) / 2);
    SetTextColor(canvas.dc(), ok ? theme_.success : theme_.error);
    DrawTextW(canvas.dc(), message.c_str(), -1, &all, DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(canvas.dc(), old);
}

void MainWindow::paint_support_title(const DRAWITEMSTRUCT& draw) const {
    Canvas canvas(draw.hDC, draw.rcItem);
    canvas.fill(canvas.bounds(), theme_.background);
    canvas.text(window_text(draw.hwndItem), canvas.bounds(), font_title_.get(), theme_.text, DT_CENTER);
}

void MainWindow::paint_support_body(const DRAWITEMSTRUCT& draw) const {
    Canvas canvas(draw.hDC, draw.rcItem);
    canvas.fill(canvas.bounds(), theme_.background);
    for (const Word& word : words_) {
        canvas.text(word.text, word.rect, (word.link ? font_link_ : font_).get(), word.link ? theme_.link : theme_.text_dim, DT_LEFT);
    }
    // The link is a button of its own under these words; its focus shows here too.
    if (shows_focus(item(kSupportLink))) {
        RECT link{};
        for (const Word& word : words_) {
            if (word.link) UnionRect(&link, &link, &word.rect);
        }
        canvas.frame(link, 0, theme_.focus, 1);
    }
}

}  // namespace oa
