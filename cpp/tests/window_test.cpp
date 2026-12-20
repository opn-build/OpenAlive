#include "platform/ui/main_window.hpp"

#include <commctrl.h>
#include <gtest/gtest.h>

#include <array>

namespace {

using namespace oa;

// Answers the message boxes of this thread.
class Answer {
public:
    explicit Answer(int button) {
        button_ = button;
        shown_ = 0;
        last_ = nullptr;
        hook_ = SetWindowsHookExW(WH_CBT, hook, nullptr, GetCurrentThreadId());
    }
    ~Answer() { UnhookWindowsHookEx(hook_); }
    int shown() const { return shown_; }

private:
    static LRESULT CALLBACK hook(int code, WPARAM wparam, LPARAM lparam) {
        wchar_t name[16]{};
        const HWND window = reinterpret_cast<HWND>(wparam);
        if (code == HCBT_ACTIVATE && GetClassNameW(window, name, 16) && std::wstring_view(name) == L"#32770") {
            if (window != last_) {
                ++shown_;
                PostMessageW(window, WM_COMMAND, button_, 0);
            }
            last_ = window;
        }
        return CallNextHookEx(nullptr, code, wparam, lparam);
    }
    static inline int button_;
    static inline int shown_;
    static inline HWND last_;
    HHOOK hook_;
};

struct WindowTest : testing::Test {
    Settings settings;
    Lang lang = Lang::en;
    int toggles = 0, closes = 0, minimized = 0;
    std::vector<ScheduleForm> schedules;
    std::vector<SettingsForm> saved_settings;
    std::vector<std::wstring> urls;
    Message answer{"done", true};
    MainWindow window{L"OpenAlive test", settings, lang,
                      {.toggle = [this] { ++toggles; },
                       .save_schedule =
                           [this](const ScheduleForm& form) {
                               schedules.push_back(form);
                               if (answer.ok) (void)form.apply(lang, settings);
                               return answer;
                           },
                       .save_settings =
                           [this](const SettingsForm& form) {
                               saved_settings.push_back(form);
                               if (answer.ok) (void)form.apply(lang, settings);
                               return answer;
                           },
                       .refresh = [] {},
                       .minimized = [this] { ++minimized; },
                       .close = [this] { ++closes; },
                       .open_url = [this](const std::wstring& url) { urls.push_back(url); }}};

    HWND item(int id) const { return GetDlgItem(window.handle(), id); }
    std::wstring text(int id) const {
        wchar_t buffer[1024]{};
        GetWindowTextW(item(id), buffer, 1024);
        return buffer;
    }
    void type(int id, const wchar_t* text) const { SetWindowTextW(item(id), text); }
    void click(int id) const { SendMessageW(item(id), BM_CLICK, 0, 0); }
    bool checked(int id) const { return SendMessageW(item(id), BM_GETCHECK, 0, 0) == BST_CHECKED; }
    bool enabled(int id) const { return IsWindowEnabled(item(id)); }
    int selected(int id) const { return static_cast<int>(SendMessageW(item(id), CB_GETCURSEL, 0, 0)); }
    int tab() const { return TabCtrl_GetCurSel(item(kTabs)); }
    void go_to(Page page) const {
        RECT r;
        TabCtrl_GetItemRect(item(kTabs), static_cast<int>(page), &r);
        const LPARAM at = MAKELPARAM((r.left + r.right) / 2, (r.top + r.bottom) / 2);
        SendMessageW(item(kTabs), WM_LBUTTONDOWN, MK_LBUTTON, at);
        SendMessageW(item(kTabs), WM_LBUTTONUP, 0, at);
    }
    bool on_page(int id) const { return GetWindowLongW(item(id), GWL_STYLE) & WS_VISIBLE; }
    void set_dpi(int dpi) const {
        RECT suggested{100, 100, 500, 500};
        SendMessageW(window.handle(), WM_DPICHANGED, MAKEWPARAM(dpi, dpi), reinterpret_cast<LPARAM>(&suggested));
    }
};

TEST_F(WindowTest, HasAFixedSizeAndATitle) {  // ADR 0018
    const LONG style = GetWindowLongW(window.handle(), GWL_STYLE);
    EXPECT_FALSE(style & (WS_THICKFRAME | WS_MAXIMIZEBOX));
    EXPECT_TRUE(style & WS_MINIMIZEBOX);
    wchar_t title[64];
    GetWindowTextW(window.handle(), title, 64);
    EXPECT_STREQ(title, L"OpenAlive test");
    EXPECT_EQ(TabCtrl_GetItemCount(item(kTabs)), 4);
    EXPECT_EQ(tab(), 0);
}

TEST_F(WindowTest, ShowsOnePageAtATime) {
    const struct { Page page; int id; } pages[] = {
        {Page::schedule, kWorkStart}, {Page::settings, kPixels}, {Page::support, kDonate}, {Page::status, kBadge}};
    for (const auto& p : pages) {
        go_to(p.page);
        EXPECT_EQ(tab(), static_cast<int>(p.page));
        for (const auto& other : pages) EXPECT_EQ(on_page(other.id), other.id == p.id) << p.id << " " << other.id;
    }
}

TEST_F(WindowTest, ShowsTheStatus) {
    settings.schedule_enabled = true;
    window.update(Status::active, "Work ends in 5 min");
    EXPECT_EQ(text(kBadge), L"\u25cf  ACTIVE");
    EXPECT_EQ(text(kNextEvent), L"Next event: Work ends in 5 min");
    EXPECT_EQ(text(kSummary), L"Work 08:00\u201318:00 \u00b7 Lunch 13:00\u201314:00");
    window.add_log("hello");
    EXPECT_NE(text(kLog).find(L"] hello\n\u2192 Work ends in 5 min"), std::wstring::npos) << to_utf8(text(kLog));
    click(kBadge);
    EXPECT_EQ(toggles, 1);
}

TEST_F(WindowTest, ShowsTheSettings) {
    EXPECT_FALSE(checked(kScheduleOn));
    EXPECT_EQ(text(kWorkStart), L"08:00");
    EXPECT_EQ(text(kWorkEnd), L"18:00");
    EXPECT_TRUE(checked(kLunchOn));
    EXPECT_EQ(text(kLunchStart), L"13:00");
    EXPECT_EQ(text(kLunchEnd), L"14:00");
    EXPECT_EQ(text(kPixels), L"25");
    EXPECT_EQ(text(kInterval), L"30");
    EXPECT_FALSE(checked(kKeyOn));
    EXPECT_EQ(selected(kKey), 0);
    EXPECT_EQ(selected(kLanguage), 1);
    EXPECT_TRUE(checked(kMinimize));
    EXPECT_FALSE(checked(kAutostart));
    EXPECT_FALSE(checked(kStartActive));
    EXPECT_EQ(selected(kTheme), 0);
}

TEST_F(WindowTest, EnablesOnlyWhatIsInUse) {
    const auto state = [&] {
        return std::array{enabled(kWorkStart), enabled(kWorkEnd), enabled(kLunchOn), enabled(kLunchStart), enabled(kLunchEnd)};
    };
    EXPECT_EQ(state(), (std::array{false, false, false, false, false}));
    click(kScheduleOn);
    EXPECT_EQ(state(), (std::array{true, true, true, true, true}));
    click(kLunchOn);
    EXPECT_EQ(state(), (std::array{true, true, true, false, false}));
    click(kScheduleOn);
    EXPECT_EQ(state(), (std::array{false, false, false, false, false}));
    EXPECT_FALSE(enabled(kKey));
    click(kKeyOn);
    EXPECT_TRUE(enabled(kKey));
}

TEST_F(WindowTest, SavesTheSchedule) {
    go_to(Page::schedule);
    click(kScheduleOn);
    type(kWorkStart, L"22:00");
    type(kWorkEnd, L"06:00");
    click(kLunchOn);
    type(kLunchStart, L"1");
    type(kLunchEnd, L"2");
    click(kSaveSchedule);
    ASSERT_EQ(schedules.size(), 1u);
    EXPECT_EQ(schedules[0], (ScheduleForm{true, "22:00", "06:00", false, "1", "2"}));
    EXPECT_EQ(text(kScheduleMessage), L"done");
}

TEST_F(WindowTest, SavesTheSettings) {
    go_to(Page::settings);
    type(kPixels, L"7");
    type(kInterval, L"");
    for (const int id : {kKeyOn, kMinimize, kAutostart, kStartActive}) click(id);
    SendMessageW(item(kKey), CB_SETCURSEL, 9, 0);
    SendMessageW(item(kLanguage), CB_SETCURSEL, 7, 0);
    SendMessageW(item(kTheme), CB_SETCURSEL, 2, 0);
    answer = {"wrong", false};
    click(kSaveSettings);
    ASSERT_EQ(saved_settings.size(), 1u);
    const SettingsForm& form = saved_settings[0];
    EXPECT_EQ(form.pixels, 7);
    EXPECT_EQ(form.interval, 0);
    EXPECT_TRUE(form.key_enabled);
    EXPECT_EQ(form.key, 9u);
    EXPECT_EQ(form.language, 7u);
    EXPECT_FALSE(form.minimize_on_close);
    EXPECT_TRUE(form.start_with_windows);
    EXPECT_TRUE(form.start_active);
    EXPECT_EQ(form.theme, 2u);
    EXPECT_EQ(text(kSettingsMessage), L"wrong");
}

TEST_F(WindowTest, ArrowsChangeNumbersWithinTheirLimits) {
    const auto press = [&](int id, WPARAM key) { SendMessageW(item(id), WM_KEYDOWN, key, 0); };
    press(kPixels, VK_UP);
    EXPECT_EQ(text(kPixels), L"26");
    type(kInterval, L"5");
    press(kInterval, VK_DOWN);
    EXPECT_EQ(text(kInterval), L"5");
    type(kPixels, L"500");
    press(kPixels, VK_UP);
    EXPECT_EQ(text(kPixels), L"500");
}

// Unsaved changes (ADR 0016)

TEST_F(WindowTest, LeavesAnUnchangedTabWithoutAsking) {
    Answer answer_box(IDCANCEL);
    go_to(Page::schedule);
    go_to(Page::settings);
    go_to(Page::status);
    EXPECT_EQ(tab(), 0);
    EXPECT_TRUE(window.confirm_leave());
    EXPECT_EQ(answer_box.shown(), 0);
}

TEST_F(WindowTest, CancelStaysWithTheChanges) {
    go_to(Page::schedule);
    type(kWorkStart, L"09:00");
    Answer answer_box(IDCANCEL);
    go_to(Page::status);
    EXPECT_EQ(answer_box.shown(), 1);
    EXPECT_EQ(tab(), 1);
    EXPECT_TRUE(on_page(kWorkStart));
    EXPECT_EQ(text(kWorkStart), L"09:00");
    EXPECT_TRUE(schedules.empty());
}

TEST_F(WindowTest, NoDiscardsTheChanges) {
    go_to(Page::settings);
    type(kPixels, L"99");
    Answer answer_box(IDNO);
    go_to(Page::status);
    EXPECT_EQ(answer_box.shown(), 1);
    EXPECT_EQ(tab(), 0);
    EXPECT_EQ(text(kPixels), L"25");
    EXPECT_TRUE(saved_settings.empty());
}

TEST_F(WindowTest, YesSavesAndLeaves) {
    go_to(Page::schedule);
    type(kWorkStart, L"09:00");
    Answer answer_box(IDYES);
    go_to(Page::settings);
    EXPECT_EQ(schedules.size(), 1u);
    EXPECT_EQ(tab(), 2);
    EXPECT_EQ(text(kScheduleMessage), L"");
}

TEST_F(WindowTest, StaysIfSavingFails) {
    go_to(Page::schedule);
    type(kWorkStart, L"x");
    answer = {"wrong", false};
    Answer answer_box(IDYES);
    go_to(Page::status);
    EXPECT_EQ(tab(), 1);
    EXPECT_EQ(text(kScheduleMessage), L"wrong");
    EXPECT_FALSE(window.confirm_leave());
}

TEST_F(WindowTest, MinimizingAndClosingAreLeftToTheApp) {
    ShowWindow(window.handle(), SW_SHOWMINNOACTIVE);
    EXPECT_EQ(minimized, 1);
    window.hide();
    SendMessageW(window.handle(), WM_CLOSE, 0, 0);
    EXPECT_EQ(closes, 1);
    EXPECT_TRUE(IsWindow(window.handle()));
}

TEST_F(WindowTest, OpensTheLinks) {
    click(kDonate);
    NMLINK link{};
    link.hdr = {item(kSupportBody), kSupportBody, static_cast<UINT>(NM_CLICK)};
    wcscpy_s(link.item.szUrl, L"https://example.com");
    SendMessageW(window.handle(), WM_NOTIFY, kSupportBody, reinterpret_cast<LPARAM>(&link));
    EXPECT_EQ(urls, (std::vector<std::wstring>{L"https://ko-fi.com/openalive", L"https://example.com"}));
}

TEST_F(WindowTest, TranslatesEverything) {
    std::vector<std::wstring> english;
    for (int id = kTabs; id < kControlEnd; ++id) english.push_back(text(id));
    type(kPixels, L"77");
    lang = Lang::es;
    SendMessageW(item(kTheme), CB_SETCURSEL, 1, 0);
    window.retranslate();
    EXPECT_EQ(text(kPixels), L"77");  // not saved yet, but kept
    EXPECT_EQ(selected(kTheme), 1);
    for (int id = kTabs; id < kControlEnd; ++id) {
        wchar_t name[32];
        GetClassNameW(item(id), name, 32);
        const std::wstring& before = english[static_cast<std::size_t>(id - kTabs)];
        const bool translated = std::wstring_view(name) != L"Edit" && std::wstring_view(name) != L"ComboBox" &&
                                id != kMouseTitle && id != kTabs && !before.empty();
        if (translated) EXPECT_NE(text(id), before) << id;
    }
    wchar_t label[64]{};
    TCITEMW tab_item{.mask = TCIF_TEXT, .pszText = label, .cchTextMax = 64};
    TabCtrl_GetItem(item(kTabs), 2, &tab_item);
    EXPECT_STREQ(label, L"Configuraci\u00f3n");
    SendMessageW(item(kKey), CB_GETLBTEXT, 0, reinterpret_cast<LPARAM>(label));
    EXPECT_STREQ(label, L"May\u00fas");
    SendMessageW(item(kTheme), CB_GETLBTEXT, 2, reinterpret_cast<LPARAM>(label));
    EXPECT_STREQ(label, L"Oscuro");
}

// ADR 0021
TEST_F(WindowTest, UsesTheChosenTheme) {
    const auto background = [&](const char* theme) {
        settings.theme = theme;
        window.reload_theme();
        const HDC dc = GetDC(window.handle());
        SendMessageW(window.handle(), WM_CTLCOLORSTATIC, reinterpret_cast<WPARAM>(dc), reinterpret_cast<LPARAM>(item(kSummary)));
        const COLORREF color = GetBkColor(dc);
        ReleaseDC(window.handle(), dc);
        return color;
    };
    HIGHCONTRASTW contrast{.cbSize = sizeof contrast};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0);
    if (contrast.dwFlags & HCF_HIGHCONTRASTON) GTEST_SKIP() << "Windows uses high contrast";
    const COLORREF light = RGB(243, 243, 243);
    const COLORREF dark = RGB(32, 32, 32);
    EXPECT_EQ(background("dark"), dark);
    EXPECT_EQ(background("light"), light);
    DWORD apps_light = 1;
    DWORD size = sizeof apps_light;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
                 RRF_RT_REG_DWORD, nullptr, &apps_light, &size);
    EXPECT_EQ(background("system"), apps_light ? light : dark);

    forced_high_contrast = true;
    for (const char* theme : {"dark", "light", "system"}) EXPECT_EQ(background(theme), GetSysColor(COLOR_WINDOW)) << theme;
    forced_high_contrast = false;
}

// Every text in every language and scaling fits in its control, controls do not
// overlap and all are inside the window (ADR 0018).
TEST_F(WindowTest, EveryTextFits) {
    for (const int dpi : {96, 120, 144, 192}) {
        set_dpi(dpi);
        for (std::size_t i = 0; i < kLanguages.size(); ++i) {
            lang = static_cast<Lang>(i);
            settings.schedule_enabled = true;
            window.retranslate();
            window.update(Status::outside_hours, next_event_text(lang, {NextEvent::Kind::work_starts, 23 * 60 + 59}));
            RECT client;
            GetClientRect(window.handle(), &client);
            std::vector<std::pair<int, RECT>> placed;
            for (int id = kTabs; id < kControlEnd; ++id) {
                const std::string where = std::string(kLanguages[i].code) + " " + std::to_string(dpi) + " dpi, control " + std::to_string(id);
                RECT r;
                GetWindowRect(item(id), &r);
                MapWindowPoints(nullptr, window.handle(), reinterpret_cast<POINT*>(&r), 2);
                EXPECT_TRUE(r.left >= 0 && r.top >= 0 && r.right <= client.right && r.bottom <= client.bottom) << where;
                placed.emplace_back(id, r);

                const HDC dc = GetDC(item(id));
                SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(item(id), WM_GETFONT, 0, 0)));
                const auto measure = [&](const std::wstring& s, UINT format) {
                    RECT needed{0, 0, r.right - r.left, 0};
                    DrawTextW(dc, s.c_str(), -1, &needed, DT_CALCRECT | DT_NOPREFIX | format);
                    return needed;
                };
                wchar_t name[32];
                GetClassNameW(item(id), name, 32);
                const std::wstring_view type = name;
                if (id == kScheduleMessage || id == kSettingsMessage) {
                    for (const StringKey key : {StringKey("settings.err_save"), StringKey("settings.err_autostart"),
                                                StringKey("schedule.err_lunch_in_work"), StringKey("schedule.err_order_work")}) {
                        const RECT n = measure(to_wide("\u2715 " + oa::text(lang, key, {{"code", "1224"}})), DT_WORDBREAK);
                        EXPECT_TRUE(n.bottom <= r.bottom - r.top && n.right <= r.right - r.left) << where;
                    }
                } else if (type == L"Button" || (type == L"Static" && id != kLog)) {
                    const RECT n = measure(text(id), DT_SINGLELINE);
                    const bool box = GetWindowLongW(item(id), GWL_STYLE) & BS_AUTOCHECKBOX;
                    const int extra = type == L"Button" ? MulDiv(box ? 24 : 16, dpi, 96) : 0;
                    EXPECT_LE(n.right + extra, r.right - r.left) << where;
                    EXPECT_LE(n.bottom, r.bottom - r.top) << where;
                }
                ReleaseDC(item(id), dc);
            }
            for (const auto& [a, ra] : placed) {
                for (const auto& [b, rb] : placed) {
                    RECT both;
                    const auto page = [](int id) { return id < kBadge ? -1 : id < kScheduleOn ? 0 : id < kMouseTitle ? 1 : id < kSupportTitle ? 2 : 3; };
                    if (a < b && (page(a) < 0 || page(a) == page(b)))
                        EXPECT_FALSE(IntersectRect(&both, &ra, &rb)) << kLanguages[i].code << " " << dpi << " " << a << " " << b;
                }
            }
        }
    }
}

TEST_F(WindowTest, ManyChangesDoNotLeak) {
    const Answer answer_box(IDNO);  // the language changes here without being chosen in the form
    const auto cycle = [&](int i) {
        lang = static_cast<Lang>(i % 8);
        window.retranslate();
        set_dpi(i % 2 ? 96 : 144);
        SendMessageW(window.handle(), WM_THEMECHANGED, 0, 0);
        go_to(static_cast<Page>(i % 4));
        const HDC screen = GetDC(nullptr);
        const HDC dc = CreateCompatibleDC(screen);
        const HBITMAP bitmap = CreateCompatibleBitmap(screen, 800, 800);
        const HGDIOBJ old = SelectObject(dc, bitmap);
        PrintWindow(window.handle(), dc, 0);
        SelectObject(dc, old);
        DeleteObject(bitmap);
        DeleteDC(dc);
        ReleaseDC(nullptr, screen);
    };
    const auto count = [](DWORD kind) { return GetGuiResources(GetCurrentProcess(), kind); };
    for (int i = 0; i < 16; ++i) cycle(i);
    const DWORD gdi = count(GR_GDIOBJECTS), user = count(GR_USEROBJECTS);
    for (int i = 0; i < 100; ++i) cycle(i);
    EXPECT_LE(count(GR_GDIOBJECTS), gdi + 2);
    EXPECT_LE(count(GR_USEROBJECTS), user + 2);
}

}  // namespace
