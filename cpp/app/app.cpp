#include "app/app.hpp"

#include "core/version.h"

#include <shellapi.h>

#include <ctime>

namespace oa {
namespace {

void open_page(const std::wstring& url) { ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }

}  // namespace

App::App(const Environment& environment)
    : autostart_(environment.autostart),
      store_(environment.storage),
      settings_(store_.load()),
      lang_(language_or_english(settings_.language)),
      manual_on_(settings_.start_active),
      notice_(OA_VERSION_STR, std::time(nullptr)) {
    notice_.recall(settings_);
    if (const auto on = autostart_.is_on()) settings_.start_with_windows = *on;  // ADR 0029
    window_ = std::make_unique<MainWindow>(
        L"OpenAlive " OA_VERSION_WSTR, settings_, lang_,
        WindowEvents{.toggle = [this] {
                         toggle();
                         window_->add_log(toggle_text(lang_, status()));
                     },
                     .save_schedule = [this](const ScheduleForm& form) { return save_schedule(form); },
                     .save_settings = [this](const SettingsForm& form) { return save_settings(form); },
                     .refresh = [this] { refresh(); },
                     .minimized =
                         [this] {
                             // Without the icon there would be no way back.
                             if (host_->tray().is_present()) hide();
                         },
                     .close = [this] { close(); },
                     .open_url = open_page,
                     .toggle_theme = [this] { toggle_theme(); },
                     .update_check = environment.fetch ? [this](bool on) { set_update_check(on); } : std::function<void(bool)>()});
    host_ = std::make_unique<HostWindow>(
        environment.host_class,
        HostEvents{.command = [this](TrayCommand command) { on_tray(command); },
                   .engine = [this](const EngineEvent& event) { on_engine(event); },
                   .conditions_changed =
                       [this] {
                           if (thread_) thread_->wake();
                           refresh();
                           look_for_update();  // the PC may have slept for days
                       },
                   .update_answered = [this] { on_update_answer(); },
                   .update_due = [this] { look_for_update(); }});
    if (environment.fetch)
        update_check_ = std::make_unique<UpdateCheck>(environment.fetch, host_->handle(), HostWindow::kUpdateMessage);
    sink_ = std::make_unique<PostingSink>(host_->handle(), HostWindow::kEngineMessage);
    thread_ = std::make_unique<TimerThread>(engine_clock_, environment.input, *sink_, TimerThread::Inputs{settings_, manual_on_});
}

App::~App() {
    thread_.reset();  // first: it posts to the host
}

void App::run() {
    look_for_update();
    window_->show();
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (IsDialogMessageW(window_->handle(), &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

Status App::status() { return status_at(settings_, manual_on_, clock_.minute_of_day()); }

void App::refresh() {
    const Status now = status();
    window_->update(now, next_event(settings_, now, clock_), clock_.minute_of_day());
    host_->tray().update(lang_, now, window_->theme());
    if (last_status_ && *last_status_ != now) {
        last_status_ = now;
        look_for_update();  // nothing of this happens while active (ADR 0025)
    }
    last_status_ = now;
}

void App::publish() {
    thread_->publish({settings_, manual_on_});
    refresh();
}

void App::toggle() {
    manual_on_ = !manual_on_;
    publish();
}

// The balloon explains where the window went, only once.
void App::hide() {
    window_->hide();
    if (!should_show_tray_hint(settings_, status())) return;
    host_->tray().show_hint();
    settings_.tray_hint_shown = true;
    (void)store_.save(settings_);  // if it fails, the balloon appears again (ADR 0013)
}

void App::close() {
    if (settings_.minimize_on_close)
        hide();
    else
        quit();
}

void App::quit() {
    // Shows what the question is about (ADR 0016).
    if (window_->has_unsaved_changes()) window_->show();
    if (window_->confirm_leave()) PostQuitMessage(0);
}

void App::on_tray(TrayCommand command) {
    switch (command) {
        case TrayCommand::none:
            break;
        case TrayCommand::show:
            window_->show();
            break;
        case TrayCommand::toggle:
            toggle();
            break;
        case TrayCommand::exit:
            quit();
            break;
        case TrayCommand::download:
            if (const auto& release = notice_.available()) open_page(to_wide(release->url));
            break;
    }
}

void App::on_engine(const EngineEvent& event) {
    if (const auto* done = std::get_if<ActionDone>(&event)) window_->add_log(action_text(lang_, *done));
    if (const auto* failed = std::get_if<ActionFailed>(&event)) window_->add_log(failure_text(lang_, *failed));
    if (std::holds_alternative<StatusChanged>(event)) refresh();
}

Message App::save_schedule(const ScheduleForm& form) {
    const Message message = form.save(lang_, settings_, store_);
    publish();
    return message;
}

// The button by the tabs saves the theme at once, apart from the form (ADR 0022). If the
// file cannot be written, the theme still lasts until the app closes; there is no form
// to report it in.
void App::toggle_theme() {
    settings_.theme = window_->is_dark() ? "light" : "dark";
    (void)store_.save(settings_);
    window_->show_saved_theme();
    refresh();  // the tray menu follows the theme
}

// Saved at once. If the file cannot be written it still lasts until the app closes, and
// the console tells.
void App::set_update_check(bool on) {
    settings_.update_check = on;
    if (on) notice_.turned_on();
    if (const Result saved = store_.save(settings_); !saved)
        window_->add_log(text(lang_, "settings.err_save", {{"code", std::to_string(saved.error())}}));
    look_for_update();
}

void App::look_for_update() {
    if (!update_check_) return;
    const auto& release = notice_.available();
    host_->tray().offer(settings_.update_check && release ? release->tag : "");
    const std::int64_t now = std::time(nullptr);
    const UpdateNotice::Step step = notice_.next(settings_, status(), now);
    if (step.notify && host_->tray().notify_update()) {
        settings_.update_notified = *step.notify;
        (void)store_.save(settings_);  // if it fails, the balloon appears again in the next run
    }
    if (step.check && !update_check_->start()) notice_.finish(settings_, std::nullopt, now);
    host_->wait_for_update(static_cast<UINT>(step.again.value_or(0) * 1000));
}

void App::on_update_answer() {
    if (!update_check_) return;  // any program can send the message
    const std::int64_t before = settings_.update_checked;
    notice_.finish(settings_, update_check_->take(), std::time(nullptr));
    if (settings_.update_checked != before) (void)store_.save(settings_);
    look_for_update();
}

Message App::save_settings(const SettingsForm& form) {
    const Lang before = lang_;
    const std::string theme = settings_.theme;
    Lang tried_lang = lang_;
    Settings tried = settings_;
    const bool valid = form.apply(tried_lang, tried).ok;
    const Message message = form.save(lang_, settings_, store_, autostart_);
    // Also when Windows refuses the change; a form that is not valid keeps what was typed.
    if (valid) window_->show_saved_autostart();
    if (lang_ != before) window_->retranslate();
    if (settings_.theme != theme) window_->reload_theme();
    publish();
    return message;
}

}  // namespace oa
