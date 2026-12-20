#include "platform/ui/main_window.hpp"

#include "platform/system_clock.hpp"
#include "platform/ui/canvas.hpp"
#include "platform/ui/dpi.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <system_error>

namespace oa {
namespace {

constexpr const wchar_t* kClass = L"OpenAliveMain";
constexpr const wchar_t* kDonateUrl = L"https://ko-fi.com/openalive";
constexpr UINT_PTR kRefreshTimer = 1;
constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;

struct Spec {
    ControlId id;
    const wchar_t* type;
    DWORD style;
    std::optional<StringKey> text;
};

constexpr DWORD kLabel = SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE;
constexpr DWORD kCentered = SS_CENTER | SS_NOPREFIX | SS_CENTERIMAGE;
constexpr DWORD kWrapped = SS_LEFT | SS_NOPREFIX;
constexpr DWORD kPush = BS_PUSHBUTTON | WS_TABSTOP;
constexpr DWORD kCheck = BS_AUTOCHECKBOX | WS_TABSTOP;
constexpr DWORD kEdit = ES_AUTOHSCROLL | WS_TABSTOP;
constexpr DWORD kNumber = kEdit | ES_NUMBER;
constexpr DWORD kList = CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_TABSTOP | WS_VSCROLL;

// In the order of ControlId.
constexpr Spec kSpecs[] = {
    {kTabs, WC_TABCONTROLW, WS_TABSTOP, {}},

    {kBadge, WC_BUTTONW, kPush, {}},
    {kNextEvent, WC_STATICW, kCentered, {}},
    {kSummary, WC_STATICW, kCentered, {}},
    {kLog, WC_STATICW, SS_OWNERDRAW, {}},

    {kScheduleOn, WC_BUTTONW, kCheck, StringKey("schedule.master_toggle")},
    {kWorkTitle, WC_STATICW, kLabel, StringKey("schedule.work_hours")},
    {kWorkStartLabel, WC_STATICW, kLabel, StringKey("schedule.start")},
    {kWorkStart, WC_EDITW, kEdit, {}},
    {kWorkEndLabel, WC_STATICW, kLabel, StringKey("schedule.end")},
    {kWorkEnd, WC_EDITW, kEdit, {}},
    {kLunchTitle, WC_STATICW, kLabel, StringKey("schedule.lunch_section")},
    {kLunchOn, WC_BUTTONW, kCheck, StringKey("schedule.lunch_toggle")},
    {kLunchStartLabel, WC_STATICW, kLabel, StringKey("schedule.start")},
    {kLunchStart, WC_EDITW, kEdit, {}},
    {kLunchEndLabel, WC_STATICW, kLabel, StringKey("schedule.end")},
    {kLunchEnd, WC_EDITW, kEdit, {}},
    {kSaveSchedule, WC_BUTTONW, kPush, StringKey("schedule.save_btn")},
    {kScheduleMessage, WC_STATICW, kWrapped, {}},

    {kMouseTitle, WC_STATICW, kLabel, StringKey("settings.mouse")},
    {kPixelsLabel, WC_STATICW, kLabel, StringKey("settings.pixels")},
    {kPixels, WC_EDITW, kNumber, {}},
    {kIntervalLabel, WC_STATICW, kLabel, StringKey("settings.interval")},
    {kInterval, WC_EDITW, kNumber, {}},
    {kKeyboardTitle, WC_STATICW, kLabel, StringKey("settings.keyboard")},
    {kKeyOn, WC_BUTTONW, kCheck, StringKey("settings.key_toggle")},
    {kKeyLabel, WC_STATICW, kLabel, StringKey("settings.key_label")},
    {kKey, WC_COMBOBOXW, kList, {}},
    {kLanguageTitle, WC_STATICW, kLabel, StringKey("settings.language")},
    {kLanguageLabel, WC_STATICW, kLabel, StringKey("settings.lang_label")},
    {kLanguage, WC_COMBOBOXW, kList, {}},
    {kBehaviorTitle, WC_STATICW, kLabel, StringKey("settings.behavior")},
    {kMinimize, WC_BUTTONW, kCheck, StringKey("settings.minimize")},
    {kAutostart, WC_BUTTONW, kCheck, StringKey("settings.autostart")},
    {kStartActive, WC_BUTTONW, kCheck, StringKey("settings.start_active")},
    {kThemeLabel, WC_STATICW, kLabel, StringKey("settings.theme_label")},
    {kTheme, WC_COMBOBOXW, kList, {}},
    {kSaveSettings, WC_BUTTONW, kPush, StringKey("settings.save_btn")},
    {kSettingsMessage, WC_STATICW, kWrapped, {}},

    {kSupportTitle, WC_STATICW, kCentered, StringKey("support.title")},
    {kSupportBody, WC_LINK, WS_TABSTOP, StringKey("support.body")},
    {kDonate, WC_BUTTONW, kPush, StringKey("support.donate_btn")},
};
static_assert(std::size(kSpecs) == kControlEnd - kTabs);

const Spec& spec_of(int id) { return kSpecs[id - kTabs]; }

constexpr StringKey kTabTexts[] = {"tab.status", "tab.schedule", "tab.settings", "tab.support"};

// In the order of ThemeChoice.
constexpr StringKey kThemeTexts[] = {"settings.theme_system", "settings.theme_light", "settings.theme_dark"};
static_assert(std::size(kThemeTexts) == kThemeNames.size());

Page page_of(int id) {
    if (id < kScheduleOn) return Page::status;
    if (id < kMouseTitle) return Page::schedule;
    if (id < kSupportTitle) return Page::settings;
    return Page::support;
}

bool is_title(int id) {
    return id == kWorkTitle || id == kLunchTitle || id == kMouseTitle || id == kKeyboardTitle || id == kLanguageTitle ||
           id == kBehaviorTitle;
}

// The rest is on the background.
bool is_on_card(int id) {
    return !is_title(id) && id > kWorkTitle && id < kSaveSettings && id != kSaveSchedule && id != kScheduleMessage;
}

bool is_type(int id, const wchar_t* type) { return std::wstring_view(spec_of(id).type) == type; }
bool is_check(int id) { return is_type(id, WC_BUTTONW) && (spec_of(id).style & BS_TYPEMASK) == BS_AUTOCHECKBOX; }

COLORREF to_colorref(Color c) { return RGB(c.r, c.g, c.b); }
COLORREF darker(COLORREF c) { return RGB(GetRValue(c) * 85 / 100, GetGValue(c) * 85 / 100, GetBValue(c) * 85 / 100); }

std::int64_t to_number(std::string_view text) {
    std::int64_t number = 0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

std::wstring window_text(HWND window) {
    std::wstring text(static_cast<std::size_t>(GetWindowTextLengthW(window)) + 1, L'\0');
    text.resize(static_cast<std::size_t>(GetWindowTextW(window, text.data(), static_cast<int>(text.size()))));
    return text;
}

}  // namespace

MainWindow::MainWindow(const std::wstring& title, const Settings& settings, const Lang& lang, WindowEvents events)
    : settings_(settings), lang_(lang), events_(std::move(events)) {
    const INITCOMMONCONTROLSEX controls{sizeof controls, ICC_STANDARD_CLASSES | ICC_TAB_CLASSES | ICC_LINK_CLASS};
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
                              MulDiv(460, system_dpi, 96), MulDiv(460, system_dpi, 96), nullptr, nullptr, type.hInstance, nullptr);
    if (!window_) throw std::system_error(static_cast<int>(GetLastError()), std::system_category());

    dpi_ = dpi_of(window_);
    load_theme();
    create_controls();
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
    ShowWindow(item(kTabs), SW_SHOWNA);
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
    for (const int id : {kTabs, kKey, kLanguage, kTheme, kPixels, kInterval})
        SetWindowSubclass(item(id), child_procedure, static_cast<UINT_PTR>(id), reinterpret_cast<DWORD_PTR>(this));
}

void MainWindow::make_fonts() {
    const auto font = [&](int points, int weight, const wchar_t* face) {
        return GdiObject<HFONT>(CreateFontW(-MulDiv(points, dpi_, 72), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face));
    };
    // The controls use the old ones until they get the new ones.
    const auto old = std::array{std::move(font_), std::move(font_title_), std::move(font_badge_)};
    font_ = font(9, FW_NORMAL, L"Segoe UI");
    font_title_ = font(9, FW_SEMIBOLD, L"Segoe UI");
    font_badge_ = font(14, FW_SEMIBOLD, L"Segoe UI");
    font_log_ = font(10, FW_NORMAL, L"Consolas");
    font_symbols_ = font(8, FW_NORMAL, L"Segoe MDL2 Assets");
    for (const Spec& spec : kSpecs) {
        const HFONT chosen = spec.id == kBadge                                ? font_badge_.get()
                             : is_title(spec.id) || spec.id == kSupportTitle ? font_title_.get()
                                                                             : font_.get();
        SendMessageW(item(spec.id), WM_SETFONT, reinterpret_cast<WPARAM>(chosen), FALSE);
    }
}

void MainWindow::load_theme() {
    theme_ = current_theme(find_theme(settings_.theme).value_or(ThemeChoice::system));
    background_.reset(CreateSolidBrush(theme_.background));
    card_.reset(CreateSolidBrush(theme_.card));
    field_.reset(CreateSolidBrush(theme_.field));
    apply_theme(window_, theme_);
    color_link();
}

void MainWindow::reload_theme() {
    load_theme();
    RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

// The usual blue cannot be read on a dark background, so there the link looks like the
// text, underlined.
void MainWindow::color_link() const {
    LITEM link{.mask = LIF_ITEMINDEX | LIF_STATE, .iLink = 0};
    link.stateMask = LIS_DEFAULTCOLORS;
    link.state = theme_.dark ? LIS_DEFAULTCOLORS : 0;
    SendMessageW(item(kSupportBody), LM_SETITEM, 0, reinterpret_cast<LPARAM>(&link));
}

// Showing and hiding

void MainWindow::show() {
    events_.refresh();
    ShowWindow(window_, SW_RESTORE);
    SetForegroundWindow(GetLastActivePopup(window_));
    SetTimer(window_, kRefreshTimer, 10'000, nullptr);
}

void MainWindow::hide() {
    KillTimer(window_, kRefreshTimer);  // nobody sees the texts
    ShowWindow(window_, SW_HIDE);
}

Page MainWindow::page() const { return static_cast<Page>(TabCtrl_GetCurSel(item(kTabs))); }

void MainWindow::show_page() {
    const Page current = page();
    for (const Spec& spec : kSpecs) {
        if (spec.id != kTabs) ShowWindow(item(spec.id), page_of(spec.id) == current ? SW_SHOWNA : SW_HIDE);
    }
    InvalidateRect(window_, nullptr, FALSE);
}

// Texts

void MainWindow::set_text(int id, std::string_view text) {
    const std::wstring wide = to_wide(text);
    if (window_text(item(id)) == wide) return;
    SetWindowTextW(item(id), wide.c_str());
    InvalidateRect(item(id), nullptr, TRUE);
}

std::string MainWindow::text_of(int id) const { return to_utf8(window_text(item(id))); }

void MainWindow::update(Status status, const std::string& next_event) {
    status_ = status;
    next_event_ = next_event;
    set_text(kBadge, text(lang_, view_of(status).badge));
    set_text(kNextEvent, text(lang_, "status.next_event", {{"event", next_event}}));
    set_text(kSummary, schedule_summary(lang_, settings_));
    // Painted by paint_log(); screen readers read this.
    set_text(kLog, std::string(text(lang_, "status.activity")) + "\n" + log_.previous() + "\n" + log_.current() +
                       "\n\u2192 " + next_event);
}

void MainWindow::add_log(std::string_view message) {
    log_.add(local_time_of_day(), message);
    update(status_, next_event_);
}

void MainWindow::retranslate() {
    for (int i = 0; i < static_cast<int>(std::size(kTabTexts)); ++i) {
        std::wstring label = to_wide(text(lang_, kTabTexts[i]));
        TCITEMW tab{.mask = TCIF_TEXT, .pszText = label.data()};
        TabCtrl_SetItem(item(kTabs), i, &tab);
    }
    for (const Spec& spec : kSpecs) {
        if (spec.text) set_text(spec.id, text(lang_, *spec.text));
    }
    color_link();  // the new text has a new link
    const auto refill = [&](int id, std::size_t count, auto label) {
        const LRESULT selected = SendMessageW(item(id), CB_GETCURSEL, 0, 0);
        SendMessageW(item(id), CB_RESETCONTENT, 0, 0);
        for (std::size_t i = 0; i < count; ++i)
            SendMessageW(item(id), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(to_wide(label(i)).c_str()));
        SendMessageW(item(id), CB_SETCURSEL, static_cast<WPARAM>(selected), 0);
    };
    refill(kKey, kKeyNames.size(), [&](std::size_t i) { return key_label(lang_, static_cast<Key>(i)); });
    refill(kTheme, kThemeNames.size(), [&](std::size_t i) { return text(lang_, kThemeTexts[i]); });
    update(status_, next_event_);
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
    // The labels look like their fields.
    InvalidateRect(window_, nullptr, FALSE);
    for (const int id : {kWorkStartLabel, kWorkEndLabel, kLunchStartLabel, kLunchEndLabel, kKeyLabel})
        InvalidateRect(item(id), nullptr, TRUE);
}

void MainWindow::show_message(int id, const Message& message) {
    (id == kScheduleMessage ? schedule_message_ok_ : settings_message_ok_) = message.ok;
    set_text(id, message.text);
    InvalidateRect(item(id), nullptr, TRUE);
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
    switch (message) {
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
            if (draw.CtlID == kLog)
                paint_log(draw);
            else if (draw.itemState & ODS_COMBOBOXEDIT)
                InvalidateRect(draw.hwndItem, nullptr, FALSE);  // paint_combo() draws all of it
            else
                paint_list_item(draw);
            return TRUE;
        }
        case WM_COMMAND:
            on_command(LOWORD(wparam), HIWORD(wparam));
            return 0;
        case WM_NOTIFY:
            return on_notify(*reinterpret_cast<const NMHDR*>(lparam), lparam);

        case WM_SIZE:
            if (wparam == SIZE_MINIMIZED) events_.minimized();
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
            events_.refresh();
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wparam) == WA_INACTIVE) last_focus_ = GetFocus();
            break;
        case WM_SETFOCUS:
            SetFocus(IsChild(window_, last_focus_) && IsWindowVisible(last_focus_) && IsWindowEnabled(last_focus_) ? last_focus_
                                                                                                                  : item(kTabs));
            return 0;

        case WM_DPICHANGED: {  // ADR 0018
            dpi_ = HIWORD(wparam);
            make_fonts();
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
    if (id == IDOK) {  // Enter. On a button it works as the space bar
        const int focused = GetDlgCtrlID(GetFocus());
        if (focused == kBadge || focused == kSaveSchedule || focused == kSaveSettings || focused == kDonate)
            SendMessageW(item(focused), BM_CLICK, 0, 0);
        return;
    }
    if (id < kTabs || id >= kControlEnd) return;
    if (is_type(id, WC_EDITW) && (code == EN_SETFOCUS || code == EN_KILLFOCUS)) {
        for (const Frame& field : fields_) {
            if (field.id == id) InvalidateRect(window_, &field.rect, FALSE);
        }
        return;
    }
    if (!is_type(id, WC_BUTTONW) || code != BN_CLICKED) return;
    switch (id) {
        case kBadge:
            events_.toggle();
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
        case kDonate:
            events_.open_url(kDonateUrl);
            break;
    }
}

LRESULT MainWindow::on_notify(const NMHDR& header, LPARAM lparam) {
    switch (header.code) {
        case TCN_SELCHANGING:
            return !confirm_leave();
        case TCN_SELCHANGE:
            clear_messages();
            show_page();
            return 0;
        case NM_CUSTOMDRAW:
            if (header.idFrom >= kTabs && header.idFrom < kControlEnd && is_type(static_cast<int>(header.idFrom), WC_BUTTONW))
                return paint_button(*reinterpret_cast<const NMCUSTOMDRAW*>(lparam));
            return CDRF_DODEFAULT;
        case NM_CLICK:
        case NM_RETURN:
            if (header.idFrom == kSupportBody) events_.open_url(reinterpret_cast<const NMLINK*>(lparam)->item.szUrl);
            return 0;
    }
    return 0;
}

LRESULT CALLBACK MainWindow::child_procedure(HWND child, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id,
                                             DWORD_PTR data) {
    auto& self = *reinterpret_cast<MainWindow*>(data);
    if (id == kPixels || id == kInterval) {
        if (message == WM_KEYDOWN && (wparam == VK_UP || wparam == VK_DOWN)) {
            const bool pixels = id == kPixels;
            const std::int64_t number = to_number(to_utf8(window_text(child))) + (wparam == VK_UP ? 1 : -1);
            const std::wstring text = std::to_wstring(std::clamp(number, pixels ? kMinPixels : kMinIntervalSeconds,
                                                                 pixels ? kMaxPixels : kMaxIntervalSeconds));
            SetWindowTextW(child, text.c_str());
            SendMessageW(child, EM_SETSEL, 0, -1);
            return 0;
        }
        return DefSubclassProc(child, message, wparam, lparam);
    }
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            if (id == kTabs)
                self.paint_tabs();
            else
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

// Layout

SIZE MainWindow::text_size(const std::wstring& text, HFONT font) const {
    const HDC dc = GetDC(window_);
    const HGDIOBJ old = SelectObject(dc, font);
    RECT r{};
    DrawTextW(dc, text.c_str(), -1, &r, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
    ReleaseDC(window_, dc);
    return {r.right, r.bottom};
}

// What a control needs to show its text, or the place of a field with its frame.
SIZE MainWindow::size_of(int id) const {
    const HWND control = item(id);
    const LONG row = px(26);
    if (is_type(id, WC_EDITW)) return {px(64), row};
    if (is_type(id, WC_COMBOBOXW)) {
        LONG widest = 0;
        for (WPARAM i = 0; i < static_cast<WPARAM>(SendMessageW(control, CB_GETCOUNT, 0, 0)); ++i) {
            wchar_t text[64]{};
            SendMessageW(control, CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(text));
            widest = std::max(widest, text_size(text, font_.get()).cx);
        }
        return {std::max<LONG>(widest + px(44), px(110)), row};
    }
    if (is_type(id, WC_LINK)) {
        SIZE size{};
        SendMessageW(control, LM_GETIDEALSIZE, static_cast<WPARAM>(px(400)), reinterpret_cast<LPARAM>(&size));
        return size;
    }
    const auto font = reinterpret_cast<HFONT>(SendMessageW(control, WM_GETFONT, 0, 0));
    const SIZE text = text_size(window_text(control), font);
    if (is_check(id)) return {text.cx + px(28), row};
    if (is_type(id, WC_BUTTONW)) return {text.cx + px(40), px(32)};
    return {text.cx + px(4), std::max<LONG>(text.cy, row)};
}

// Puts the controls of a page from top to bottom. Without `place` it only measures.
class MainWindow::Flow {
public:
    static constexpr int kFill = 0;  // in a row, takes the rest of the width

    Flow(MainWindow& window, Page page, int width, bool place) : w_(window), page_(page), width_(width), place_(place) {}

    int y = 0;
    int needed = 0;  // width

    void gap(int size) { y += w_.px(size); }

    void card(auto content) {
        const int top = y;
        inset_ = w_.px(12);
        gap(8);
        content();
        gap(8);
        inset_ = 0;
        if (place_) w_.cards_.push_back({static_cast<int>(page_), {margin(), top, width_ - margin(), y}});
    }

    void row(std::initializer_list<int> ids) {
        const int space = w_.px(8);
        int fixed = 0;
        int height = 0;
        for (const int id : ids) {
            if (id == kFill) continue;
            const SIZE size = w_.size_of(id);
            fixed += size.cx + space;
            height = std::max<int>(height, size.cy);
        }
        fixed -= space;
        const int left = margin() + inset_;
        needed = std::max(needed, fixed + 2 * left);
        if (place_) {
            const auto fills = std::ranges::count(ids, kFill);
            const int extra = fills ? (width_ - 2 * left - fixed) / static_cast<int>(fills) : 0;
            int x = left;
            for (const int id : ids) {
                if (id == kFill) {
                    x += extra;
                    continue;
                }
                const int width = w_.size_of(id).cx;
                put(id, {x, y, x + width, y + height});
                x += width + space;
            }
        }
        y += height;
    }

    // One control over the whole width.
    void wide(int id, int height) {
        const int left = margin() + inset_;
        needed = std::max<int>(needed, w_.size_of(id).cx + 2 * left);
        if (place_) put(id, {left, y, width_ - left, y + w_.px(height)});
        y += w_.px(height);
    }

private:
    int margin() const { return w_.px(14); }

    void put(int id, RECT r) {
        const HWND control = w_.item(id);
        if (is_type(id, WC_COMBOBOXW)) {
            // The item height sets the height of the closed list.
            SendMessageW(control, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), r.bottom - r.top - 6);
            SendMessageW(control, CB_SETITEMHEIGHT, 0, w_.px(22));
        }
        if (is_type(id, WC_EDITW)) {
            w_.fields_.push_back({id, r});
            const int line = w_.text_size(L"0", w_.font_.get()).cy;
            InflateRect(&r, -w_.px(8), -(r.bottom - r.top - line) / 2);
        }
        SetWindowPos(control, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
    }

    MainWindow& w_;
    Page page_;
    int width_;
    bool place_;
    int inset_ = 0;
};

// Returns the height that the page uses, of the given one.
int MainWindow::flow(Page page, int width, int height, bool place, int& needed) {
    constexpr int kFill = Flow::kFill;
    Flow f(*this, page, width, place);
    f.gap(48);  // the tabs
    switch (page) {
        case Page::status: {
            f.wide(kBadge, 120);
            f.gap(14);
            f.wide(kNextEvent, 22);
            f.wide(kSummary, 20);
            f.gap(14);
            f.y = std::max(f.y, height - px(96 + 14));
            if (place) {
                const int left = px(14);
                SetWindowPos(item(kLog), nullptr, left, f.y, width - 2 * left, px(96), SWP_NOZORDER | SWP_NOACTIVATE);
            }
            f.gap(96);
            break;
        }
        case Page::schedule:
            f.row({kScheduleOn});
            f.gap(4);
            f.row({kWorkTitle});
            f.card([&] { f.row({kWorkStartLabel, kWorkStart, kFill, kWorkEndLabel, kWorkEnd, kFill}); });
            f.gap(4);
            f.row({kLunchTitle});
            f.card([&] {
                f.row({kLunchOn});
                f.gap(6);
                f.row({kLunchStartLabel, kLunchStart, kFill, kLunchEndLabel, kLunchEnd, kFill});
            });
            f.gap(12);
            f.row({kSaveSchedule});
            f.gap(6);
            f.wide(kScheduleMessage, 34);
            break;
        case Page::settings:
            f.row({kMouseTitle});
            f.card([&] { f.row({kPixelsLabel, kPixels, kFill, kIntervalLabel, kInterval}); });
            f.row({kKeyboardTitle});
            f.card([&] { f.row({kKeyOn, kFill, kKeyLabel, kKey}); });
            f.row({kLanguageTitle});
            f.card([&] { f.row({kLanguageLabel, kFill, kLanguage}); });
            f.row({kBehaviorTitle});
            f.card([&] {
                f.row({kMinimize});
                f.row({kAutostart});
                f.row({kStartActive});
                f.row({kThemeLabel, kFill, kTheme});
            });
            f.gap(10);
            f.row({kSaveSettings});
            f.gap(6);
            f.wide(kSettingsMessage, 34);
            break;
        case Page::support:
            f.gap(40);
            f.row({kFill, kSupportTitle, kFill});
            f.gap(8);
            f.row({kFill, kSupportBody, kFill});
            f.gap(16);
            f.row({kFill, kDonate, kFill});
            break;
    }
    f.gap(8);
    needed = std::max(needed, f.needed);
    return f.y;
}

void MainWindow::lay_out() {
    TabCtrl_SetPadding(item(kTabs), px(12), px(6));
    TabCtrl_SetItemSize(item(kTabs), 0, px(34));
    RECT last_tab{};
    TabCtrl_GetItemRect(item(kTabs), static_cast<int>(std::size(kTabTexts)) - 1, &last_tab);

    // The messages wrap, so they do not count for the width.
    const std::string schedule_message = text_of(kScheduleMessage);
    const std::string settings_message = text_of(kSettingsMessage);
    clear_messages();

    constexpr Page pages[] = {Page::status, Page::schedule, Page::settings, Page::support};
    int width = std::max<int>(px(424), last_tab.right + px(16));
    int height = 0;
    for (const Page page : pages) height = std::max(height, flow(page, 0, 0, false, width));
    cards_.clear();
    fields_.clear();
    int unused = 0;
    for (const Page page : pages) flow(page, width, height, true, unused);
    SetWindowPos(item(kTabs), nullptr, px(8), 0, width - px(16), px(40), SWP_NOZORDER | SWP_NOACTIVATE);

    set_text(kScheduleMessage, schedule_message);
    set_text(kSettingsMessage, settings_message);
    const SIZE size = window_size(window_, {width, height}, dpi_);
    SetWindowPos(window_, nullptr, 0, 0, size.cx, size.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

// Painting

bool MainWindow::shows_focus(HWND control) const {
    return GetFocus() == control && !(SendMessageW(control, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
}

LRESULT MainWindow::color_text(HDC dc, int id) const {
    COLORREF color = theme_.text;
    if (is_title(id) || id == kSummary) color = theme_.high_contrast ? theme_.text : theme_.text_dim;
    if (id == kScheduleMessage) color = schedule_message_ok_ ? theme_.success : theme_.error;
    if (id == kSettingsMessage) color = settings_message_ok_ ? theme_.success : theme_.error;
    const bool labels_field = id == kWorkStartLabel || id == kWorkEndLabel || id == kLunchStartLabel || id == kLunchEndLabel || id == kKeyLabel;
    if (labels_field && !IsWindowEnabled(item(id + 1))) color = theme_.text_dim;
    SetTextColor(dc, color);

    const bool edit = id >= kTabs && id < kControlEnd && is_type(id, WC_EDITW);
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
        canvas.fill(client, theme_.background);
        const int corner = theme_.high_contrast ? 0 : px(6);
        for (const Frame& card : cards_) {
            if (card.id == static_cast<int>(page())) canvas.box(card.rect, corner, theme_.card, theme_.border);
        }
        for (const Frame& field : fields_) {
            if (page_of(field.id) != page()) continue;
            const bool focused = GetFocus() == item(field.id);
            canvas.box(field.rect, corner * 2 / 3, theme_.field, focused ? theme_.accent : theme_.border, focused ? px(2) : 1);
        }
    }
    EndPaint(window_, &paint);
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
        for (int i = 0; i < static_cast<int>(std::size(kTabTexts)); ++i) {
            RECT r;
            TabCtrl_GetItemRect(tabs, i, &r);
            const COLORREF other = theme_.high_contrast ? theme_.text : theme_.text_dim;
            canvas.text(to_wide(text(lang_, kTabTexts[i])), r, font_.get(), i == selected ? theme_.text : other, DT_CENTER);
            if (i != selected) continue;
            canvas.round_rect({r.left + px(10), r.bottom - px(4), r.right - px(10), r.bottom - px(1)}, px(1), theme_.accent);
            if (shows_focus(tabs)) {
                InflateRect(&r, -px(3), -px(5));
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
    const bool pressed = draw.uItemState & CDIS_SELECTED;
    const bool disabled = !IsWindowEnabled(control);
    const std::wstring label = window_text(control);
    const int corner = theme_.high_contrast ? 0 : px(6);

    if (is_check(id)) {
        const int size = px(16);
        const int top = (client.bottom - size) / 2;
        const RECT box{px(1), top, px(1) + size, top + size};
        const bool checked = is_checked(id);
        const COLORREF strong = disabled ? theme_.text_dim : theme_.accent;
        canvas.box(box, corner / 2, checked ? strong : theme_.field, checked ? strong : theme_.text_dim);
        if (checked) canvas.text(L"\uE73E", box, font_symbols_.get(), disabled ? theme_.card : theme_.accent_text, DT_CENTER);
        RECT r{box.right + px(7), 0, client.right, client.bottom};
        canvas.text(label, r, font_.get(), disabled ? theme_.text_dim : theme_.text, DT_LEFT);
        if (shows_focus(control)) {
            r = {r.left - px(3), px(3), client.right, client.bottom - px(3)};
            SetTextColor(canvas.dc(), theme_.text);
            SetBkColor(canvas.dc(), theme_.card);
            DrawFocusRect(canvas.dc(), &r);
        }
        return CDRF_SKIPDEFAULT;
    }

    COLORREF fill = id == kBadge ? to_colorref(view_of(status_).color) : theme_.accent;
    COLORREF color = id == kBadge ? RGB(255, 255, 255) : theme_.accent_text;
    if (theme_.high_contrast) {
        fill = GetSysColor(COLOR_BTNFACE);
        color = GetSysColor(COLOR_BTNTEXT);
        canvas.box(client, 0, fill, color);
    } else {
        canvas.round_rect(client, corner, pressed ? darker(fill) : fill);
    }
    canvas.text(label, client, id == kBadge ? font_badge_.get() : font_.get(), color, DT_CENTER);
    if (shows_focus(control)) {
        RECT r = client;
        InflateRect(&r, -px(4), -px(4));
        SetDCBrushColor(canvas.dc(), color);
        FrameRect(canvas.dc(), &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    return CDRF_SKIPDEFAULT;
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
        canvas.box(client, theme_.high_contrast ? 0 : px(4), theme_.field, focused ? theme_.accent : theme_.border, focused ? px(2) : 1);
        const COLORREF color = IsWindowEnabled(combo) ? theme_.text : theme_.text_dim;
        RECT r{px(8), 0, client.right - px(24), client.bottom};
        canvas.text(window_text(combo), r, font_.get(), color, DT_LEFT);
        r = {client.right - px(24), 0, client.right - px(4), client.bottom};
        canvas.text(L"\uE70D", r, font_symbols_.get(), color, DT_CENTER);
    }
    EndPaint(combo, &paint);
}

void MainWindow::paint_list_item(const DRAWITEMSTRUCT& draw) const {
    if (draw.itemID == static_cast<UINT>(-1)) return;
    wchar_t text[64]{};
    SendMessageW(draw.hwndItem, CB_GETLBTEXT, draw.itemID, reinterpret_cast<LPARAM>(text));
    const bool selected = draw.itemState & ODS_SELECTED;
    Canvas canvas(draw.hDC, draw.rcItem);
    RECT r = canvas.bounds();
    canvas.fill(r, selected ? theme_.accent : theme_.field);
    r.left += px(8);
    canvas.text(text, r, font_.get(), selected ? theme_.accent_text : theme_.text, DT_LEFT);
}

void MainWindow::paint_log(const DRAWITEMSTRUCT& draw) const {
    Canvas canvas(draw.hDC, draw.rcItem);
    const RECT all = canvas.bounds();
    canvas.fill(all, theme_.background);
    canvas.box(all, theme_.high_contrast ? 0 : px(6), theme_.card, theme_.border);
    const COLORREF dim = theme_.high_contrast ? theme_.text : theme_.text_dim;
    RECT row{px(12), px(5), all.right - px(12), px(25)};
    canvas.text(to_wide(text(lang_, "status.activity")), row, font_.get(), dim, DT_LEFT);
    const int line = px(22);
    row = {row.left, row.bottom, row.right, row.bottom + line};
    canvas.text(to_wide(log_.previous()), row, font_log_.get(), dim, DT_LEFT);
    OffsetRect(&row, 0, line);
    canvas.fill({1, row.top, all.right - 1, row.bottom}, theme_.highlight);
    canvas.text(to_wide(log_.current()), row, font_log_.get(), theme_.log_current, DT_LEFT);
    OffsetRect(&row, 0, line);
    canvas.text(L"\u2192 " + to_wide(next_event_), row, font_log_.get(), theme_.text, DT_LEFT);
}

}  // namespace oa
