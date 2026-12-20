#include "app/app.hpp"

#include <shellapi.h>

namespace oa {

App::App(const Environment& environment)
    : autostart_(environment.autostart),
      store_(environment.storage),
      settings_(store_.load()),
      lang_(language_or_english(settings_.language)),
      manual_on_(settings_.start_active) {
    window_ = std::make_unique<MainWindow>(
        L"OpenAlive " OPENALIVE_VERSION, settings_, lang_,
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
                     .open_url =
                         [](const std::wstring& url) {
                             ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                         }});
    host_ = std::make_unique<HostWindow>(
        environment.host_class,
        HostEvents{.command = [this](TrayCommand command) { on_tray(command); },
                   .engine = [this](const EngineEvent& event) { on_engine(event); },
                   .conditions_changed =
                       [this] {
                           if (thread_) thread_->wake();
                           refresh();
                       }});
    sink_ = std::make_unique<PostingSink>(host_->handle(), HostWindow::kEngineMessage);
    thread_ = std::make_unique<TimerThread>(engine_clock_, environment.input, *sink_, TimerThread::Inputs{settings_, manual_on_});
}

App::~App() {
    thread_.reset();  // first: it posts to the host
}

void App::run() {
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
    window_->update(now, next_event_text(lang_, next_event(settings_, now, clock_)));
    host_->tray().update(lang_, now);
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

Message App::save_settings(const SettingsForm& form) {
    const Lang before = lang_;
    const std::string theme = settings_.theme;
    const Message message = form.save(lang_, settings_, store_, autostart_);
    if (lang_ != before) window_->retranslate();
    if (settings_.theme != theme) window_->reload_theme();
    publish();
    return message;
}

}  // namespace oa
