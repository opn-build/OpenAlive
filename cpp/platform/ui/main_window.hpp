// The main window: four tabs of native controls, painted to follow the theme.
#pragma once
#include "core/presentation.hpp"
#include "platform/ui/theme.hpp"
#include "platform/windows.hpp"

#include <commctrl.h>

#include <functional>
#include <string>
#include <vector>

namespace oa {

// In the order of the Tab key. A label goes right before its field, which is also how
// screen readers find the name of the field.
enum ControlId : int {
    kTabs = 100,

    kBadge,
    kNextEvent,
    kSummary,
    kLog,

    kScheduleOn,
    kWorkTitle,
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

    kMouseTitle,
    kPixelsLabel,
    kPixels,
    kIntervalLabel,
    kInterval,
    kKeyboardTitle,
    kKeyOn,
    kKeyLabel,
    kKey,
    kLanguageTitle,
    kLanguageLabel,
    kLanguage,
    kBehaviorTitle,
    kMinimize,
    kAutostart,
    kStartActive,
    kThemeLabel,
    kTheme,
    kSaveSettings,
    kSettingsMessage,

    kSupportTitle,
    kSupportBody,
    kDonate,

    kControlEnd
};

enum class Page { status, schedule, settings, support };

struct WindowEvents {
    std::function<void()> toggle;
    std::function<Message(const ScheduleForm&)> save_schedule;
    std::function<Message(const SettingsForm&)> save_settings;
    std::function<void()> refresh;    // the window is visible and its texts need an update
    std::function<void()> minimized;
    std::function<void()> close;
    std::function<void(const std::wstring&)> open_url;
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

    void update(Status status, const std::string& next_event);
    void add_log(std::string_view message);
    void retranslate();
    void reload_theme();

    bool has_unsaved_changes() const;
    // If the current tab has unsaved changes, asks what to do with them. True if it can
    // be left: they were saved or discarded (ADR 0016).
    bool confirm_leave();

private:
    struct Frame {
        int id;
        RECT rect;
    };
    class Flow;

    static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    static LRESULT CALLBACK child_procedure(HWND child, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id,
                                            DWORD_PTR self);
    LRESULT on_message(UINT message, WPARAM wparam, LPARAM lparam);
    void on_command(int id, int code);
    LRESULT on_notify(const NMHDR& header, LPARAM lparam);

    HWND item(int id) const { return GetDlgItem(window_, id); }
    int px(int size) const { return MulDiv(size, dpi_, 96); }
    Page page() const;

    void create_controls();
    void make_fonts();
    void load_theme();
    void color_link() const;
    void set_text(int id, std::string_view text);
    std::string text_of(int id) const;
    void set_checked(int id, bool on) const;
    bool is_checked(int id) const;

    void load_forms();
    ScheduleForm schedule_form() const;
    SettingsForm settings_form() const;
    bool save();
    void sync_enabled();
    void show_page();
    void show_message(int id, const Message& message);
    void clear_messages();

    SIZE text_size(const std::wstring& text, HFONT font) const;
    SIZE size_of(int id) const;
    void lay_out();
    int flow(Page page, int width, int height, bool place, int& needed);

    void paint();
    void paint_tabs() const;
    void paint_combo(HWND combo) const;
    LRESULT paint_button(const NMCUSTOMDRAW& draw) const;
    void paint_log(const DRAWITEMSTRUCT& draw) const;
    void paint_list_item(const DRAWITEMSTRUCT& draw) const;
    LRESULT color_text(HDC dc, int id) const;
    bool shows_focus(HWND control) const;

    const Settings& settings_;
    const Lang& lang_;
    WindowEvents events_;

    HWND window_ = nullptr;
    int dpi_ = 96;
    Theme theme_{};
    GdiObject<HBRUSH> background_, card_, field_;
    GdiObject<HFONT> font_, font_title_, font_badge_, font_log_, font_symbols_;
    std::vector<Frame> cards_;   // by page
    std::vector<Frame> fields_;  // by control

    Status status_ = Status::manual_off;
    std::string next_event_;
    ActivityLog log_;
    bool schedule_message_ok_ = true;
    bool settings_message_ok_ = true;
    bool asking_ = false;
    HWND last_focus_ = nullptr;
};

}  // namespace oa
