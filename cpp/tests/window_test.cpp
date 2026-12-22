#include "app/app.hpp"
#include "fake_storage.hpp"

#include <commctrl.h>
#include <gtest/gtest.h>

#include <array>
#include <cmath>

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
    int theme_toggles = 0;
    std::vector<bool> update_checks;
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
                       .open_url = [this](const std::wstring& url) { urls.push_back(url); },
                       .toggle_theme = [this] { ++theme_toggles; },
                       .update_check = [this](bool on) { update_checks.push_back(on); }}};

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
    // The color that the window paints at a point of a drawn control.
    COLORREF painted(int id, int x, int y) const {
        RECT r;
        GetClientRect(item(id), &r);
        const HDC screen = GetDC(nullptr);
        const HDC dc = CreateCompatibleDC(screen);
        const HBITMAP bitmap = CreateCompatibleBitmap(screen, r.right, r.bottom);
        const HGDIOBJ old = SelectObject(dc, bitmap);
        DRAWITEMSTRUCT draw{.CtlType = ODT_STATIC, .CtlID = static_cast<UINT>(id), .itemAction = ODA_DRAWENTIRE,
                            .hwndItem = item(id), .hDC = dc, .rcItem = r};
        SendMessageW(window.handle(), WM_DRAWITEM, static_cast<WPARAM>(id), reinterpret_cast<LPARAM>(&draw));
        const COLORREF color = GetPixel(dc, x, y);
        SelectObject(dc, old);
        DeleteObject(bitmap);
        DeleteDC(dc);
        ReleaseDC(nullptr, screen);
        return color;
    }
    // The same for a button that the window paints in its custom draw.
    COLORREF painted_button(int id, int x, int y) const {
        RECT r;
        GetClientRect(item(id), &r);
        const HDC screen = GetDC(nullptr);
        const HDC dc = CreateCompatibleDC(screen);
        const HBITMAP bitmap = CreateCompatibleBitmap(screen, r.right, r.bottom);
        const HGDIOBJ old = SelectObject(dc, bitmap);
        NMCUSTOMDRAW draw{.hdr = {item(id), static_cast<UINT_PTR>(id), static_cast<UINT>(NM_CUSTOMDRAW)},
                          .dwDrawStage = CDDS_PREPAINT, .hdc = dc, .rc = r};
        SendMessageW(window.handle(), WM_NOTIFY, static_cast<WPARAM>(id), reinterpret_cast<LPARAM>(&draw));
        const COLORREF color = GetPixel(dc, x, y);
        SelectObject(dc, old);
        DeleteObject(bitmap);
        DeleteDC(dc);
        ReleaseDC(nullptr, screen);
        return color;
    }
    // In the coordinates of the client area.
    // Under the title bar, as the design measures them (ADR 0023).
    RECT place_of(int id) const {
        RECT r;
        GetWindowRect(item(id), &r);
        MapWindowPoints(nullptr, window.handle(), reinterpret_cast<POINT*>(&r), 2);
        OffsetRect(&r, 0, -window.caption());
        return r;
    }
    SIZE client() const {
        RECT r;
        GetClientRect(window.handle(), &r);
        return {r.right, r.bottom - window.caption()};
    }
    void light() {
        set_dpi(96);
        settings.theme = "light";
        window.reload_theme();
    }
    int width_of(int id) const {
        RECT r;
        GetClientRect(item(id), &r);
        return r.right;
    }
    bool high_contrast() const {
        HIGHCONTRASTW contrast{.cbSize = sizeof contrast};
        SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0);
        return contrast.dwFlags & HCF_HIGHCONTRASTON;
    }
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

// ADR 0022: the same size for every tab, and in every language (ADR 0023).
TEST_F(WindowTest, IsCompact) {
    set_dpi(96);
    EXPECT_EQ(client().cx, 440);
    EXPECT_EQ(client().cy, 340);
    for (const Page page : {Page::schedule, Page::settings, Page::support}) {
        go_to(page);
        EXPECT_EQ(client().cx, 440);
        EXPECT_EQ(client().cy, 340);
    }
    // The test changes only the scaling of the content, not that of the title bar, so
    // the client area cannot be checked here.
    set_dpi(144);
    EXPECT_EQ(place_of(kLog).left, 18);
    EXPECT_EQ(place_of(kLog).bottom, 492);
    // The same in every language: what does not fit is cut (ADR 0023).
    set_dpi(96);
    for (std::size_t i = 0; i < kLanguages.size(); ++i) {
        lang = static_cast<Lang>(i);
        window.retranslate();
        EXPECT_EQ(client().cx, 440) << kLanguages[i].code;
        EXPECT_EQ(client().cy, 340) << kLanguages[i].code;
    }
}

// ADR 0023: a message too long for its three lines ends with an ellipsis, and a tooltip
// shows it whole.
TEST_F(WindowTest, ShowsWholeTheTextsItCuts) {
    go_to(Page::settings);
    TTTOOLINFOW tool{.cbSize = sizeof tool, .hwnd = window.handle(), .uId = reinterpret_cast<UINT_PTR>(item(kSettingsMessage))};
    const auto has_tip = [&] { return SendMessageW(window.tooltips(), TTM_GETTOOLINFOW, 0, reinterpret_cast<LPARAM>(&tool)) != 0; };
    answer = {"\u2715 short", false};
    click(kSaveSettings);
    EXPECT_FALSE(has_tip());
    std::string words;
    for (int i = 0; i < 40; ++i) words += "word ";
    answer = {"\u2715 " + words, false};
    click(kSaveSettings);
    EXPECT_TRUE(has_tip());
    answer = {"\u2713 done", true};
    click(kSaveSettings);
    EXPECT_FALSE(has_tip());
}

// ADR 0023: the window draws the title bar, 32 high, over the client area.
TEST_F(WindowTest, HasATitleBarOfItsOwn) {
    for (const int dpi : {96, 144}) {
        set_dpi(dpi);
        const int band = MulDiv(32, dpi, 96);
        EXPECT_EQ(window.caption(), band);
        // A fake change of scaling leaves the borders of the system as they were.
        if (dpi == 96) {
            RECT r;
            GetClientRect(window.handle(), &r);
            EXPECT_EQ(r.right, 440);
            EXPECT_EQ(r.bottom, 340 + band);
        }
        const auto hit = [&](int x, int y) {
            POINT at{x, y};
            ClientToScreen(window.handle(), &at);
            return SendMessageW(window.handle(), WM_NCHITTEST, 0, MAKELPARAM(at.x, at.y));
        };
        EXPECT_EQ(hit(MulDiv(18, dpi, 96), band / 2), HTSYSMENU) << dpi;
        EXPECT_EQ(hit(MulDiv(200, dpi, 96), band / 2), HTCAPTION) << dpi;
        EXPECT_EQ(hit(MulDiv(200, dpi, 96), band + MulDiv(18, dpi, 96)), HTCLIENT) << dpi;
        EXPECT_EQ(place_of(kTabs).top, 0) << dpi;
    }
    // The version, for the taskbar and screen readers.
    wchar_t title[64];
    GetWindowTextW(window.handle(), title, 64);
    EXPECT_STREQ(title, L"OpenAlive test");
}

TEST_F(WindowTest, PlacesTheFormsAsTheDesign) {
    set_dpi(96);
    const auto expect = [&](int id, RECT wanted) {
        const RECT r = place_of(id);
        EXPECT_EQ(r.top, wanted.top) << id;
        EXPECT_EQ(r.bottom, wanted.bottom) << id;
        if (wanted.left >= 0) EXPECT_EQ(r.left, wanted.left) << id;
        if (wanted.right >= 0) EXPECT_EQ(r.right, wanted.right) << id;
    };
    expect(kBadge, {12, 49, 428, 129});
    expect(kNextEvent, {16, 141, 424, 197});
    expect(kLog, {12, 209, 428, 328});
    // The box of a check box is at x 25; the control starts 4 before, for the focus.
    expect(kScheduleOn, {21, 78, -1, 102});
    const RECT field = place_of(kWorkStart);  // the line of text, in the middle of its frame at y 110..136
    EXPECT_NEAR((field.top + field.bottom) / 2.0, 123, 1);
    EXPECT_GE(field.left, 65 + 8);
    expect(kSaveSchedule, {-1, 251, 428, 281});
    expect(kKey, {-1, 110, 415, 136});
    expect(kTheme, {-1, 178, 415, 204});
    expect(kMinimize, {21, 212, -1, 236});
    expect(kStartActive, {21, 260, -1, 284});
    expect(kSaveSettings, {-1, 299, 428, 329});
    expect(kDonate, {-1, 217, -1, 249});
    expect(kUpdateCheck, {8, 276, 432, 332});  // the card at 12, 280, and room for the focus around it
    expect(kThemeToggle, {400, 0, 436, 36});
}

TEST_F(WindowTest, SupportIsAHeartAfterTheOtherTabs) {
    set_dpi(96);
    RECT r[4];
    for (int i = 0; i < 4; ++i) TabCtrl_GetItemRect(item(kTabs), i, &r[i]);
    EXPECT_EQ(r[0].left, 6);
    for (int i = 1; i < 4; ++i) EXPECT_EQ(r[i].left, r[i - 1].right + 2) << i;
    EXPECT_EQ(r[3].right - r[3].left, 36);
    EXPECT_EQ(r[3].bottom - r[3].top, 36);
    wchar_t label[64]{};
    TCITEMW tab_item{.mask = TCIF_TEXT, .pszText = label, .cchTextMax = 64};
    TabCtrl_GetItem(item(kTabs), 3, &tab_item);
    EXPECT_STREQ(label, L"Support");  // what screen readers say
    go_to(Page::support);
    EXPECT_EQ(tab(), 3);
    EXPECT_TRUE(on_page(kDonate));
}

// A real click asks first where it fell: the whole of every tab is the tab control's,
// or the click goes to the window behind and nothing happens.
TEST_F(WindowTest, ClicksReachEveryTab) {
    set_dpi(96);
    for (int i = 0; i < 4; ++i) {
        RECT r;
        TabCtrl_GetItemRect(item(kTabs), i, &r);
        POINT at{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
        ClientToScreen(item(kTabs), &at);
        EXPECT_EQ(SendMessageW(item(kTabs), WM_NCHITTEST, 0, MAKELPARAM(at.x, at.y)), HTCLIENT) << i;
        const HWND under = ChildWindowFromPointEx(window.handle(), [&] { POINT p = at; ScreenToClient(window.handle(), &p); return p; }(),
                                                  CWP_SKIPINVISIBLE | CWP_SKIPTRANSPARENT);
        EXPECT_EQ(under, item(kTabs)) << i;
    }
}

// The order of the Tab key is the order on the screen.
TEST_F(WindowTest, TabGoesAsTheEyes) {
    const auto stops = [&](Page page) {
        go_to(page);
        std::vector<int> ids;
        for (HWND child = GetWindow(window.handle(), GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
            const int id = GetDlgCtrlID(child);
            if (id == kTabs || id == kThemeToggle) continue;
            if ((GetWindowLongW(child, GWL_STYLE) & WS_TABSTOP) && on_page(id)) ids.push_back(id);
        }
        return ids;
    };
    EXPECT_EQ(stops(Page::status), (std::vector<int>{kBadge}));
    EXPECT_EQ(stops(Page::schedule),
              (std::vector<int>{kScheduleOn, kWorkStart, kWorkEnd, kLunchOn, kLunchStart, kLunchEnd, kSaveSchedule}));
    EXPECT_EQ(stops(Page::settings), (std::vector<int>{kPixels, kInterval, kKeyOn, kKey, kLanguage, kTheme, kMinimize,
                                                        kAutostart, kStartActive, kSaveSettings}));
    EXPECT_EQ(stops(Page::support), (std::vector<int>{kSupportLink, kDonate, kUpdateCheck}));
}

// An & is a letter, not the mark of a shortcut (ADR 0022).
TEST_F(WindowTest, TitlesKeepTheirAmpersand) {
    EXPECT_EQ(text(kMouseTitle), L"Mouse & keyboard");
    EXPECT_TRUE(GetWindowLongW(item(kMouseTitle), GWL_STYLE) & SS_NOPREFIX);
}

// ADR 0029: the Microsoft Store updates the app, so there is nothing to choose.
TEST_F(WindowTest, HasNoNoticeOfNewVersionsInTheStore) {
    const MainWindow store(L"OpenAlive test", settings, lang, {});
    const auto child = [&](int id) { return GetDlgItem(store.handle(), id); };
    const auto visible = [&](int id) { return (GetWindowLongW(child(id), GWL_STYLE) & WS_VISIBLE) != 0; };
    for (int i = 0; i < 3; ++i) SendMessageW(child(kTabs), WM_KEYDOWN, VK_RIGHT, 0);
    ASSERT_EQ(TabCtrl_GetCurSel(child(kTabs)), 3);
    EXPECT_TRUE(visible(kDonate));
    EXPECT_FALSE(visible(kUpdateCheck));
    // The rest takes the room of the card.
    go_to(Page::support);
    RECT with, without;
    GetWindowRect(item(kDonate), &with);
    MapWindowPoints(nullptr, window.handle(), reinterpret_cast<POINT*>(&with), 2);
    GetWindowRect(child(kDonate), &without);
    MapWindowPoints(nullptr, store.handle(), reinterpret_cast<POINT*>(&without), 2);
    EXPECT_GT(without.top, with.top);
}

// ADR 0029: saving may find that Windows has something else.
TEST_F(WindowTest, ShowsTheAutostartOfWindows) {
    go_to(Page::settings);
    EXPECT_FALSE(checked(kAutostart));
    settings.start_with_windows = true;
    window.show_saved_autostart();
    EXPECT_TRUE(checked(kAutostart));
    EXPECT_FALSE(window.has_unsaved_changes());
}

// ADR 0025: saved at once, so it is never an unsaved change.
TEST_F(WindowTest, TellsWhenTheNoticeOfNewVersionsChanges) {
    EXPECT_FALSE(checked(kUpdateCheck));
    go_to(Page::support);
    EXPECT_TRUE(on_page(kUpdateCheck));
    click(kUpdateCheck);
    click(kUpdateCheck);
    EXPECT_EQ(update_checks, (std::vector<bool>{true, false}));
    EXPECT_FALSE(window.has_unsaved_changes());
    settings.update_check = true;
    const MainWindow other(L"OpenAlive test", settings, lang, {});
    EXPECT_EQ(SendMessageW(GetDlgItem(other.handle(), kUpdateCheck), BM_GETCHECK, 0, 0), BST_CHECKED);
}

// ADR 0027: the whole card is a check box, drawn as a switch.
TEST_F(WindowTest, PaintsTheNoticeOfNewVersionsAsASwitch) {
    if (high_contrast()) GTEST_SKIP() << "Windows uses high contrast";
    struct Look { const char* theme; COLORREF card, border, track, knob; };
    const COLORREF on = RGB(0x1A, 0x7F, 0x45), white = RGB(255, 255, 255);
    set_dpi(96);
    go_to(Page::support);
    for (const Look& look : {Look{"light", white, RGB(0xE0, 0xE5, 0xE2), RGB(0xB7, 0xC0, 0xBB), white},
                             Look{"dark", RGB(0x1E, 0x24, 0x20), RGB(0x2A, 0x32, 0x2D), RGB(0x3A, 0x44, 0x3E), RGB(0xC2, 0xCC, 0xC6)}}) {
        settings.theme = look.theme;
        window.reload_theme();
        SendMessageW(item(kUpdateCheck), BM_SETCHECK, BST_UNCHECKED, 0);
        // From the corner of the control, 8 and 276 in the design.
        EXPECT_EQ(painted_button(kUpdateCheck, 300, 28), look.card) << look.theme;
        EXPECT_EQ(painted_button(kUpdateCheck, 200, 4), look.border) << look.theme;
        EXPECT_EQ(painted_button(kUpdateCheck, 381, 28), look.knob) << look.theme;
        EXPECT_EQ(painted_button(kUpdateCheck, 397, 28), look.track) << look.theme;
        SendMessageW(item(kUpdateCheck), BM_SETCHECK, BST_CHECKED, 0);
        EXPECT_EQ(painted_button(kUpdateCheck, 381, 28), on) << look.theme;
        EXPECT_EQ(painted_button(kUpdateCheck, 397, 28), white) << look.theme;
    }
    // Without the colors of the theme, on and off still look different.
    forced_high_contrast = true;
    window.reload_theme();
    const COLORREF track_on = painted_button(kUpdateCheck, 381, 28);
    SendMessageW(item(kUpdateCheck), BM_SETCHECK, BST_UNCHECKED, 0);
    const COLORREF track_off = painted_button(kUpdateCheck, 397, 28);
    forced_high_contrast = false;
    EXPECT_NE(track_on, track_off);
}

TEST_F(WindowTest, EnterChangesTheNoticeOfNewVersions) {
    window.show();
    go_to(Page::support);
    SetFocus(item(kUpdateCheck));
    if (GetFocus() != item(kUpdateCheck)) GTEST_SKIP() << "The window cannot have the focus";
    SendMessageW(window.handle(), WM_COMMAND, IDOK, 0);
    EXPECT_TRUE(checked(kUpdateCheck));
    EXPECT_EQ(update_checks, (std::vector<bool>{true}));

    // The focus: a ring of 2, and 2 more to the card.
    if (high_contrast()) return;
    light();
    SendMessageW(window.handle(), WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
    EXPECT_EQ(painted_button(kUpdateCheck, 200, 0), RGB(0x1A, 0x7F, 0x45));
    EXPECT_EQ(painted_button(kUpdateCheck, 200, 1), RGB(0x1A, 0x7F, 0x45));
    EXPECT_EQ(painted_button(kUpdateCheck, 200, 2), RGB(0xF4, 0xF6, 0xF5));
    SetFocus(item(kDonate));
    EXPECT_EQ(painted_button(kUpdateCheck, 200, 0), RGB(0xF4, 0xF6, 0xF5));
}

TEST_F(WindowTest, ExplainsTheNoticeOfNewVersionsInATooltip) {
    const auto tip = [&] {
        wchar_t buffer[256]{};
        TTTOOLINFOW tool{.cbSize = sizeof tool, .hwnd = window.handle(), .uId = reinterpret_cast<UINT_PTR>(item(kUpdateCheck))};
        tool.lpszText = buffer;
        SendMessageW(window.tooltips(), TTM_GETTEXTW, 256, reinterpret_cast<LPARAM>(&tool));
        return std::wstring(buffer);
    };
    EXPECT_EQ(tip(), L"Checks GitHub once a day");
    lang = Lang::es;
    window.retranslate();
    EXPECT_EQ(tip(), L"Consulta GitHub una vez al d\u00eda");
}

TEST_F(WindowTest, TheSwitchDoesNotLeak) {
    go_to(Page::support);
    const auto cycle = [&](int i) {
        click(kUpdateCheck);
        settings.theme = i % 2 ? "dark" : "light";
        window.reload_theme();
        painted_button(kUpdateCheck, 0, 0);
    };
    const auto count = [](DWORD kind) { return GetGuiResources(GetCurrentProcess(), kind); };
    for (int i = 0; i < 4; ++i) cycle(i);
    const DWORD gdi = count(GR_GDIOBJECTS), user = count(GR_USEROBJECTS);
    for (int i = 0; i < 20; ++i) cycle(i);
    EXPECT_LE(count(GR_GDIOBJECTS), gdi + 2);
    EXPECT_LE(count(GR_USEROBJECTS), user + 2);
}

// ADR 0022: nothing moves on its own.
// ADR 0023: the console moves only where someone sees it, and never if Windows shows
// fewer animations.
TEST_F(WindowTest, AnimatesTheConsoleOnlyWhenItShows) {
    constexpr UINT_PTR console = 2;
    const auto pump = [] {
        MSG message;
        while (PeekMessageW(&message, nullptr, WM_APP, WM_APP, PM_REMOVE)) DispatchMessageW(&message);
    };
    const auto runs = [&] {
        pump();
        // Stopping it tells whether it ran; the next change starts it again.
        const bool on = KillTimer(window.handle(), console);
        if (on) SetTimer(window.handle(), console, GetCaretBlinkTime(), nullptr);
        return on;
    };
    forced_animations = true;
    EXPECT_FALSE(runs());  // hidden
    window.show();
    EXPECT_TRUE(runs());
    go_to(Page::settings);
    EXPECT_FALSE(runs());
    go_to(Page::status);
    EXPECT_TRUE(runs());

    // An entry is typed a letter at a time; with more than three waiting, all appear.
    window.add_log("Mouse \u00b125px");
    EXPECT_TRUE(window.is_typing());
    for (int i = 0; i < 20; ++i) SendMessageW(window.handle(), WM_TIMER, console, 0);
    Sleep(200);
    SendMessageW(window.handle(), WM_TIMER, console, 0);
    EXPECT_FALSE(window.is_typing());
    for (int i = 0; i < 5; ++i) window.add_log("Mouse \u00b125px");
    EXPECT_FALSE(window.is_typing());

    window.hide();
    EXPECT_FALSE(runs());
    window.add_log("Mouse \u00b125px");
    EXPECT_FALSE(window.is_typing());

    forced_animations = false;
    window.show();
    EXPECT_FALSE(runs());
    window.add_log("Mouse \u00b125px");
    EXPECT_FALSE(window.is_typing());
    window.hide();

    // The cursor blinks at the rate of the text caret; if that one does not blink,
    // the console moves only while it types.
    forced_animations = true;
    forced_blink_time = INFINITE;
    window.show();
    EXPECT_FALSE(runs());
    window.add_log("Mouse \u00b125px");
    EXPECT_TRUE(window.is_typing());
    EXPECT_TRUE(runs());
    for (int i = 0; i < 20; ++i) SendMessageW(window.handle(), WM_TIMER, console, 0);
    Sleep(200);
    SendMessageW(window.handle(), WM_TIMER, console, 0);
    EXPECT_FALSE(window.is_typing());
    EXPECT_FALSE(runs());
    window.hide();
    forced_blink_time.reset();
    forced_animations.reset();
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
    settings.work_start = "08:00";
    window.update(Status::active, {NextEvent::Kind::work_ends, 5}, 17 * 60 + 55);
    EXPECT_EQ(text(kBadge), L"Active");
    EXPECT_EQ(text(kNextEvent), L"Next event: Work ends in 5 min\nWork 08:00\u201318:00 \u00b7 Lunch 13:00\u201314:00");
    window.add_log("hello");
    EXPECT_NE(text(kLog).find(L"] hello\n\u2192 Work ends in 5 min"), std::wstring::npos) << to_utf8(text(kLog));
    window.update(Status::manual_off, {NextEvent::Kind::switched_off}, 0);
    EXPECT_EQ(text(kBadge), L"Inactive");
    EXPECT_EQ(text(kNextEvent), L"Next event: No event (manual OFF)\nWork 08:00\u201318:00 \u00b7 Lunch 13:00\u201314:00");
    settings.schedule_enabled = false;
    window.update(Status::manual_off, {NextEvent::Kind::switched_off}, 0);
    EXPECT_EQ(text(kNextEvent), L"Next event: No event (manual OFF)");
}

TEST_F(WindowTest, TheStatusCardSwitchesTheAppOnAndOff) {
    click(kBadge);
    EXPECT_EQ(toggles, 1);
    // A quick second click on a drawn button comes as a double click.
    SendMessageW(window.handle(), WM_COMMAND, MAKEWPARAM(kBadge, BN_DOUBLECLICKED), reinterpret_cast<LPARAM>(item(kBadge)));
    EXPECT_EQ(toggles, 2);
    EXPECT_TRUE(GetWindowLongW(item(kBadge), GWL_STYLE) & WS_TABSTOP);
}

// ADR 0022
TEST_F(WindowTest, HasAThemeButtonOnEveryPage) {
    EXPECT_EQ(text(kThemeToggle), L"Switch theme");  // what screen readers say
    for (const Page page : {Page::schedule, Page::settings, Page::support, Page::status}) {
        go_to(page);
        EXPECT_TRUE(on_page(kThemeToggle));
    }
    RECT tabs, toggle;
    GetWindowRect(item(kTabs), &tabs);
    GetWindowRect(item(kThemeToggle), &toggle);
    EXPECT_LE(tabs.right, toggle.left);
    click(kThemeToggle);
    EXPECT_EQ(theme_toggles, 1);
    EXPECT_TRUE(GetWindowLongW(item(kThemeToggle), GWL_STYLE) & WS_TABSTOP);
}

TEST_F(WindowTest, ShowsTheSavedThemeInTheForm) {
    settings.theme = "dark";
    window.show_saved_theme();
    EXPECT_EQ(selected(kTheme), 2);
    EXPECT_FALSE(window.has_unsaved_changes());
    settings.theme = "light";
    window.show_saved_theme();
    EXPECT_EQ(selected(kTheme), 1);
}

// The colors of the design (ADR 0022), at 96 dpi and in the light theme.
TEST_F(WindowTest, PaintsTheToggleInTheColorOfTheStatus) {
    if (high_contrast()) GTEST_SKIP() << "Windows uses high contrast";
    light();
    const COLORREF white = RGB(255, 255, 255);
    const struct { Status status; COLORREF fill, track; bool on; } cases[] = {
        {Status::active, RGB(0x1A, 0x7F, 0x45), RGB(0x63, 0xA8, 0x81), true},
        {Status::outside_hours, RGB(0xEC, 0x8B, 0x34), RGB(0xC4, 0x6A, 0x1C), true},  // the left of the gradient (ADR 0023)
        {Status::lunch, RGB(0xEC, 0x8B, 0x34), RGB(0xC4, 0x6A, 0x1C), true},
        {Status::manual_off, RGB(0xC2, 0x36, 0x2F), RGB(0xCF, 0x62, 0x5D), false},
    };
    // The knob of the switch is at x 389..407 when on and 369..387 when off; the
    // button starts at x 12 and y 49.
    for (const auto& c : cases) {
        window.update(c.status, {NextEvent::Kind::switched_off}, 0);
        const int s = static_cast<int>(c.status);
        EXPECT_EQ(painted_button(kBadge, 6, 40), c.fill) << s;
        EXPECT_EQ(painted_button(kBadge, 398 - 12, 89 - 49), c.on ? white : c.track) << s;
        EXPECT_EQ(painted_button(kBadge, 378 - 12, 89 - 49), c.on ? c.track : white) << s;
    }
    // Orange goes darker to the right, and its text is dark brown, not white.
    window.update(Status::outside_hours, {NextEvent::Kind::switched_off}, 0);
    EXPECT_EQ(painted_button(kBadge, 409, 6), RGB(0xE2, 0x74, 0x2A));
    bool brown = false;
    for (int x = 62; x < 200 && !brown; ++x) brown = painted_button(kBadge, x, 40) == RGB(0x3D, 0x18, 0x03);
    EXPECT_TRUE(brown);
}

TEST_F(WindowTest, PaintsTheBarOfTheWorkHours) {
    if (high_contrast()) GTEST_SKIP() << "Windows uses high contrast";
    light();
    settings.schedule_enabled = true;  // 08:00-18:00, lunch 13:00-14:00
    settings.work_start = "08:00";
    window.update(Status::active, {NextEvent::Kind::work_ends, 38}, 17 * 60 + 22);
    // The card starts at x 16 and y 141; the bar is 408 wide at y 169..175.
    const int now = static_cast<int>(std::lround(408 * 562.0 / 600));
    EXPECT_EQ(painted(kNextEvent, now, 166 - 141), RGB(0x18, 0x21, 0x1C));  // the mark, above the bar
    EXPECT_EQ(painted(kNextEvent, 20, 172 - 141), RGB(0x1F, 0x9D, 0x55));   // gone
    EXPECT_EQ(painted(kNextEvent, 404, 172 - 141), RGB(0xE3, 0xE8, 0xE5));  // to come
    window.update(Status::manual_off, {NextEvent::Kind::switched_off}, 17 * 60 + 22);
    EXPECT_EQ(painted(kNextEvent, 20, 172 - 141), RGB(0x8C, 0x96, 0x90));  // gone, while off
    settings.schedule_enabled = false;
    window.update(Status::active, {NextEvent::Kind::no_schedule}, 17 * 60 + 22);
    EXPECT_EQ(painted(kNextEvent, 20, 172 - 141), RGB(0xF4, 0xF6, 0xF5));  // no bar
}

TEST_F(WindowTest, PaintsTheConsoleDark) {
    if (high_contrast()) GTEST_SKIP() << "Windows uses high contrast";
    const struct { const char* theme; COLORREF background; } cases[] = {{"light", RGB(0x0F, 0x15, 0x12)},
                                                                         {"dark", RGB(0x0B, 0x0F, 0x0D)}};
    for (const auto& c : cases) {
        settings.theme = c.theme;
        window.reload_theme();
        EXPECT_EQ(painted(kLog, width_of(kLog) / 2, 12), c.background) << c.theme;  // right of the title
    }
}

TEST_F(WindowTest, ShowsTheSettings) {
    EXPECT_FALSE(checked(kScheduleOn));
    EXPECT_EQ(text(kWorkStart), L"09:00");  // ADR 0028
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

// Windows would write it in its own gray (ADR 0022).
TEST_F(WindowTest, WritesDisabledFieldsInTheSecondColor) {
    if (high_contrast()) GTEST_SKIP() << "Windows uses high contrast";
    for (const char* theme : {"light", "dark"}) {
        settings.theme = theme;
        window.reload_theme();
        ASSERT_FALSE(enabled(kLunchStart));
        RECT r;
        GetClientRect(item(kLunchStart), &r);
        const HDC screen = GetDC(nullptr);
        const HDC dc = CreateCompatibleDC(screen);
        const HBITMAP bitmap = CreateCompatibleBitmap(screen, r.right, r.bottom);
        const HGDIOBJ old = SelectObject(dc, bitmap);
        SendMessageW(item(kLunchStart), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(dc), PRF_CLIENT);
        const COLORREF dim = std::string_view(theme) == "light" ? RGB(0x56, 0x61, 0x5B) : RGB(0x9D, 0xA9, 0xA2);
        bool found = false;
        for (int y = 0; y < r.bottom; ++y) {
            for (int x = 0; x < r.right; ++x) {
                EXPECT_NE(GetPixel(dc, x, y), GetSysColor(COLOR_GRAYTEXT)) << theme;
                found |= GetPixel(dc, x, y) == dim;
            }
        }
        EXPECT_TRUE(found) << theme;
        SelectObject(dc, old);
        DeleteObject(bitmap);
        DeleteDC(dc);
        ReleaseDC(nullptr, screen);
    }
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
    type(kWorkStart, L"10:00");
    Answer answer_box(IDCANCEL);
    go_to(Page::status);
    EXPECT_EQ(answer_box.shown(), 1);
    EXPECT_EQ(tab(), 1);
    EXPECT_TRUE(on_page(kWorkStart));
    EXPECT_EQ(text(kWorkStart), L"10:00");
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
    type(kWorkStart, L"10:00");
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
    EXPECT_EQ(text(kSupportLink), L"open source");
    EXPECT_TRUE(GetWindowLongW(item(kSupportLink), GWL_STYLE) & WS_TABSTOP);
    RECT body = place_of(kSupportBody), link = place_of(kSupportLink), both;
    EXPECT_TRUE(IntersectRect(&both, &body, &link) && EqualRect(&both, &link));  // over its words
    click(kSupportLink);
    EXPECT_EQ(urls, (std::vector<std::wstring>{L"https://ko-fi.com/openalive",
                                               L"https://github.com/opn-build/OpenAlive/blob/main/LICENSE"}));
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
                                id != kSupportLink && id != kLanguageTitle && id != kTabs && !before.empty();  // "General" in Spanish too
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
        SendMessageW(window.handle(), WM_CTLCOLORSTATIC, reinterpret_cast<WPARAM>(dc), reinterpret_cast<LPARAM>(item(kWorkTitle)));
        const COLORREF color = GetBkColor(dc);
        ReleaseDC(window.handle(), dc);
        return color;
    };
    HIGHCONTRASTW contrast{.cbSize = sizeof contrast};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0);
    if (contrast.dwFlags & HCF_HIGHCONTRASTON) GTEST_SKIP() << "Windows uses high contrast";
    const COLORREF light = RGB(0xF4, 0xF6, 0xF5);  // ADR 0022
    const COLORREF dark = RGB(0x16, 0x1B, 0x18);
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
            window.update(Status::outside_hours, {NextEvent::Kind::work_starts, 23 * 60 + 59}, 0);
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
                // Spanish, English and Portuguese fit whole; in the other languages a text
                // may end with an ellipsis, and a tooltip shows it whole (ADR 0023).
                const bool whole = lang == Lang::es || lang == Lang::en || lang == Lang::pt_br;
                TTTOOLINFOW tool{.cbSize = sizeof tool, .hwnd = window.handle(), .uId = reinterpret_cast<UINT_PTR>(item(id))};
                const bool tip = SendMessageW(window.tooltips(), TTM_GETTOOLINFOW, 0, reinterpret_cast<LPARAM>(&tool));
                if ((id == kScheduleMessage || id == kSettingsMessage) && whole) {
                    for (const StringKey key : {StringKey("settings.err_save"), StringKey("settings.err_autostart"),
                                                StringKey("schedule.err_lunch_in_work"), StringKey("schedule.err_order_work")}) {
                        const RECT n = measure(to_wide("\u2715 " + oa::text(lang, key, {{"code", "1224"}})), DT_WORDBREAK);
                        EXPECT_TRUE(n.bottom <= r.bottom - r.top && n.right <= r.right - r.left) << where;
                    }
                } else if ((type == L"Button" && id != kThemeToggle && id != kSupportLink) || (type == L"Static" && id != kLog && id != kNextEvent && id != kSupportBody)) {
                    const RECT n = measure(text(id), DT_SINGLELINE);
                    const bool box = GetWindowLongW(item(id), GWL_STYLE) & BS_AUTOCHECKBOX;
                    if (id == kUpdateCheck) {  // whole in every language: its tooltip explains it (ADR 0027)
                        EXPECT_LE(n.right, MulDiv(367 - 65, dpi, 96)) << where;
                        EXPECT_TRUE(tip) << where;
                        ReleaseDC(item(id), dc);
                        continue;
                    }
                    const int extra = type == L"Button" ? MulDiv(box ? 24 : 16, dpi, 96) : 0;
                    if (n.right + extra > r.right - r.left) EXPECT_TRUE(!whole && tip) << where;
                    if (whole) EXPECT_FALSE(tip) << where;
                    EXPECT_LE(n.bottom, r.bottom - r.top) << where;
                }
                ReleaseDC(item(id), dc);
            }
            for (const auto& [a, ra] : placed) {
                for (const auto& [b, rb] : placed) {
                    RECT both;
                    const auto page = [](int id) { return id < kBadge ? -1 : id < kWorkTitle ? 0 : id < kMouseTitle ? 1 : id < kSupportTitle ? 2 : 3; };
                    const bool link = a == kSupportBody && b == kSupportLink;  // over its words
                    if (a < b && !link && (page(a) < 0 || page(a) == page(b)))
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

// The whole application, hidden, as from the Microsoft Store (ADR 0029).

struct NoInput : Input {
    Result move_by(std::int32_t, std::int32_t) override { return {}; }
    Result set_cursor(Position) override { return {}; }
    Result tap(Key) override { return {}; }
    std::optional<Position> cursor() override { return {}; }
    std::optional<Duration> since_last_input() override { return {}; }
    std::optional<bool> session_locked() override { return {}; }
};

// The user turned it off in the settings of Windows.
struct RefusedAutostart : Autostart {
    Result set(bool enabled) override {
        calls.push_back(enabled);
        return std::unexpected<ErrorCode>(ERROR_ACCESS_DENIED);
    }
    std::optional<bool> is_on() override { return false; }
    std::vector<bool> calls;
};

struct StoreAppTest : testing::Test {
    static constexpr const wchar_t* kHost = L"OpenAliveStoreAppTestHost";
    FakeStorage storage;
    RefusedAutostart autostart;
    NoInput input;
    App app{{kHost, storage, autostart, input, {}}};
    HWND window = find();

    // Only among the windows of this thread: the user may have the app open.
    static HWND find() {
        HWND found = nullptr;
        EnumThreadWindows(GetCurrentThreadId(), [](HWND each, LPARAM result) -> BOOL {
            if (!GetDlgItem(each, kSaveSettings)) return TRUE;
            *reinterpret_cast<HWND*>(result) = each;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&found));
        return found;
    }
    void SetUp() override {
        ASSERT_TRUE(window);
        for (int i = 0; i < 2; ++i) SendMessageW(item(kTabs), WM_KEYDOWN, VK_RIGHT, 0);
        ASSERT_EQ(TabCtrl_GetCurSel(item(kTabs)), static_cast<int>(Page::settings));
    }
    HWND item(int id) const { return GetDlgItem(window, id); }
    void click(int id) const { SendMessageW(item(id), BM_CLICK, 0, 0); }
    bool checked(int id) const { return SendMessageW(item(id), BM_GETCHECK, 0, 0) == BST_CHECKED; }
    std::wstring message() const {
        wchar_t buffer[256]{};
        GetWindowTextW(item(kSettingsMessage), buffer, 256);
        return buffer;
    }
};

TEST_F(StoreAppTest, IgnoresAnAnswerAboutNewVersionsThatNobodyAskedFor) {
    const HWND host = FindWindowW(kHost, nullptr);
    ASSERT_TRUE(host);
    SendMessageW(host, HostWindow::kUpdateMessage, 0, 0);  // any program can send it
    EXPECT_FALSE(storage.text);
}

TEST_F(StoreAppTest, UnchecksTheBoxIfWindowsRefusesAndDoesNotInsist) {
    click(kAutostart);
    ASSERT_TRUE(checked(kAutostart));
    click(kSaveSettings);
    EXPECT_NE(message().find(L"(code 5)"), std::wstring::npos) << message();
    EXPECT_FALSE(checked(kAutostart));

    SetWindowTextW(item(kInterval), L"77");
    click(kSaveSettings);
    EXPECT_EQ(message().find(L"(code 5)"), std::wstring::npos) << message();
    EXPECT_EQ(autostart.calls, std::vector<bool>{true});
    EXPECT_EQ(parse_settings(storage.text.value_or("")).mouse_interval_seconds, 77);
}

TEST_F(StoreAppTest, KeepsTheBoxIfTheFormIsNotValid) {
    click(kAutostart);
    SetWindowTextW(item(kInterval), L"1");
    click(kSaveSettings);
    EXPECT_TRUE(checked(kAutostart));
    EXPECT_TRUE(autostart.calls.empty());
}

}  // namespace
