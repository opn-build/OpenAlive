// The main window: four tabs of native controls, painted to follow the theme (ADR 0022).
#pragma once
#include "core/presentation.hpp"
#include "platform/ui/canvas.hpp"
#include "platform/ui/theme.hpp"
#include "platform/windows.hpp"

#include <commctrl.h>

#include <array>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace oa {

// In the order of the Tab key, which is the order on the screen. A label goes right
// before its field, which is also how screen readers find the name of the field.
enum ControlId : int {
    kTabs = 100,
    kThemeToggle,  // on every page, at the right of the tabs (ADR 0022)

    kBadge,      // the status button, which switches the app on and off
    kNextEvent,  // the next event, with the bar of the work hours
    kLog,

    kWorkTitle,
    kScheduleOn,
    kWorkStartLabel,
    kWorkStart,
    kWorkEndLabel,
    kWorkEnd,
    kLunchTitle,
    kLunchOn,
    kLunchStartLabel,
    kLunchStart,
    kLunchEndLabel,
    kLunchEnd,
    kSaveSchedule,
    kScheduleMessage,

    kMouseTitle,  // mouse and keyboard
    kPixelsLabel,
    kPixels,
    kIntervalLabel,
    kInterval,
    kKeyOn,
    kKeyLabel,
    kKey,
    kLanguageTitle,  // general
    kLanguageLabel,
    kLanguage,
    kThemeLabel,
    kTheme,
    kMinimize,
    kAutostart,
    kStartActive,
    kSaveSettings,
    kSettingsMessage,

    kSupportTitle,
    kSupportBody,
    kSupportLink,  // over the words of the link in the body
    kDonate,
    kUpdateCheck,  // the notice of new versions (ADR 0025)

    kControlEnd
};

enum class Page { status, schedule, settings, support };

// Only for the test programs: as if Windows showed animations, or did not.
inline std::optional<bool> forced_animations;
// For the tests: the blink time of the caret, instead of the one of Windows.
inline std::optional<UINT> forced_blink_time;

struct WindowEvents {
    std::function<void()> toggle;
    std::function<Message(const ScheduleForm&)> save_schedule;
    std::function<Message(const SettingsForm&)> save_settings;
    std::function<void()> refresh;    // the window is visible and its texts need an update
    std::function<void()> minimized;
    std::function<void()> close;
    std::function<void(const std::wstring&)> open_url;
    std::function<void()> toggle_theme;  // the light one if the window is dark, else the dark one
    std::function<void(bool)> update_check;  // turned on or off; without it the notice is not offered (ADR 0029)
};

class MainWindow {
public:
    // The settings and the language belong to the caller and outlive the window. The
    // caller calls retranslate() after changing the language, and reload_theme() after
    // changing the theme.
    MainWindow(const std::wstring& title, const Settings& settings, const Lang& lang, WindowEvents events);
    ~MainWindow();
    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    HWND handle() const { return window_; }

    void show();
    void hide();

    // The minute of the day places the mark on the bar of the work hours.
    void update(Status status, const NextEvent& event, int minute_of_day);
    void add_log(std::string_view message);
    void retranslate();
    void reload_theme();
    // After the theme was saved apart from the form, which then shows it.
    void show_saved_theme();
    // After the settings took it from Windows (ADR 0029).
    void show_saved_autostart();
    bool is_dark() const { return theme_.dark; }
    const Theme& theme() const { return theme_; }
    // The height of the title bar the window draws in its client area, or 0 when the
    // system draws it, as with high contrast (ADR 0023).
    int caption() const { return own_caption_ ? MulDiv(32, dpi_, 96) : 0; }
    // An entry of the console is being typed (ADR 0023).
    bool is_typing() const { return typing_; }
    // The tooltips of the texts cut with an ellipsis (ADR 0023).
    HWND tooltips() const { return tooltips_; }

    bool has_unsaved_changes() const;
    // If the current tab has unsaved changes, asks what to do with them. True if it can
    // be left: they were saved or discarded (ADR 0016).
    bool confirm_leave();

private:
    struct Frame {
        int id;
        RECT rect;
    };
    // A word of the text of the Support tab, where it goes in its control.
    struct Word {
        std::wstring text;
        RECT rect;
        bool link;
    };

    static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    static LRESULT CALLBACK child_procedure(HWND child, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id,
                                            DWORD_PTR self);
    LRESULT on_message(UINT message, WPARAM wparam, LPARAM lparam);
    void on_command(int id, int code);
    LRESULT on_notify(const NMHDR& header, LPARAM lparam);
    LRESULT on_tabs(UINT message, WPARAM wparam, LPARAM lparam);

    bool offers_update_notice() const { return static_cast<bool>(events_.update_check); }
    HWND item(int id) const { return GetDlgItem(window_, id); }
    int px(int size) const { return MulDiv(size, dpi_, 96); }
    float scale() const { return static_cast<float>(dpi_) / 96; }
    Page page() const;
    void select_page(int index);

    void create_controls();
    void make_fonts();
    void load_theme();
    void set_text(int id, std::string_view text);
    std::string text_of(int id) const;
    std::wstring upper(const std::wstring& text) const;
    void set_checked(int id, bool on) const;
    bool is_checked(int id) const;

    void load_forms();
    ScheduleForm schedule_form() const;
    SettingsForm settings_form() const;
    bool save();
    void sync_enabled();
    void show_page();
    void show_message(int id, const Message& message);
    bool message_fits(int id) const;
    void clear_messages();

    int text_width(const std::wstring& text, HFONT font) const;
    int width_of(int id) const;
    int combo_width(int id, int least) const;
    void place(int id, RECT r);
    void lay_out();
    void lay_out_tabs();
    void lay_out_status(int width);
    void lay_out_schedule(int width);
    void lay_out_settings(int width);
    void lay_out_support(int width);
    void show_cut_texts();
    int wrap_support(int width);

    bool animates() const;
    void type_next();
    void finish_typing();
    void run_console();
    void on_console_timer();
    RECT log_row(int index) const;
    RECT prompt_cursor() const;
    static UINT blink_time();
    bool cursor_on() const;
    COLORREF cursor_color() const;

    void paint();
    void extend_frame() const;
    void paint_caption(Canvas& canvas) const;
    void paint_tabs() const;
    void paint_combo(HWND combo) const;
    void paint_disabled_field(HWND field, HDC dc) const;
    LRESULT paint_button(const NMCUSTOMDRAW& draw) const;
    void paint_status(Canvas& canvas, const NMCUSTOMDRAW& draw) const;
    void paint_glyph(Canvas& canvas, Glyph glyph, COLORREF color) const;
    void paint_check(Canvas& canvas, const NMCUSTOMDRAW& draw) const;
    void paint_event(const DRAWITEMSTRUCT& draw) const;
    void paint_toggle(const DRAWITEMSTRUCT& draw) const;
    void paint_log(const DRAWITEMSTRUCT& draw) const;
    void paint_title(const DRAWITEMSTRUCT& draw) const;
    void paint_message(const DRAWITEMSTRUCT& draw) const;
    void paint_update_card(Canvas& canvas, const NMCUSTOMDRAW& draw) const;
    void paint_support_title(const DRAWITEMSTRUCT& draw) const;
    void paint_support_body(const DRAWITEMSTRUCT& draw) const;
    void paint_list_item(const DRAWITEMSTRUCT& draw) const;
    LRESULT color_text(HDC dc, int id) const;
    bool shows_focus(HWND control) const;
    const ToneColors& tone() const;

    const Settings& settings_;
    const Lang& lang_;
    WindowEvents events_;

    HWND window_ = nullptr;
    HWND tooltips_ = nullptr;
    int dpi_ = 96;
    Theme theme_{};
    GdiObject<HBRUSH> background_, card_, field_;
    GdiObject<HFONT> font_, font_strong_, font_small_, font_message_, font_group_, font_chip_;
    GdiObject<HFONT> font_toggle_, font_title_, font_link_, font_log_, font_console_title_;
    GdiObject<HFONT> font_caption_, font_version_;
    Icon small_icon_;
    bool own_caption_ = false;
    std::array<RECT, 4> tab_rects_{};
    std::vector<Frame> cards_;     // by page
    std::vector<Frame> dividers_;  // by page; the lines inside the cards
    std::vector<Frame> fields_;    // by control
    std::vector<Word> words_;      // of the Support tab
    RECT heart_{};                 // of the Support tab, in the window
    std::wstring link_url_;

    Status status_ = Status::manual_off;
    NextEvent event_{NextEvent::Kind::switched_off};
    int minute_ = 0;
    std::string next_event_;  // as text
    ActivityLog log_;
    struct Waiting {
        int time;
        std::string message;
    };
    std::deque<Waiting> waiting_;  // entries not yet typed
    bool typing_ = false;
    std::size_t typed_ = 0;        // letters of the newest entry shown
    ULONGLONG pause_until_ = 0;    // after the last letter
    UINT console_frame_ = 0;       // the interval of the console timer; 0 when stopped
    bool cursor_lit_ = true;       // the phase of the blink of the cursor
    bool schedule_message_ok_ = true;
    bool settings_message_ok_ = true;
    bool asking_ = false;
    HWND last_focus_ = nullptr;
};

}  // namespace oa
