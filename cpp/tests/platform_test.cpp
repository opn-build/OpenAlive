#include "platform/config_file.hpp"
#include "platform/host_window.hpp"
#include "platform/package.hpp"
#include "platform/run_entry.hpp"
#include "platform/single_instance.hpp"
#include "platform/startup_task.hpp"
#include "platform/system_clock.hpp"
#include "platform/system_input.hpp"
#include "platform/timer_thread.hpp"
#include "platform/tray.hpp"
#include "platform/update_check.hpp"
#include "core/version.h"

#include <gtest/gtest.h>
#include <shellapi.h>
#include <wtsapi32.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <thread>

namespace {

using namespace oa;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

std::wstring unique_name(const wchar_t* prefix) { return prefix + std::to_wstring(GetCurrentProcessId()); }

// config.json

class ConfigFileTest : public testing::Test {
protected:
    void SetUp() override { fs::create_directories(folder); }
    void TearDown() override { fs::remove_all(folder); }

    static std::string content(const fs::path& path) {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), {}};
    }
    void put(const std::string& text) { std::ofstream(path, std::ios::binary) << text; }
    std::ptrdiff_t files() { return std::distance(fs::directory_iterator(folder), {}); }

    fs::path folder = fs::temp_directory_path() / unique_name(L"openalive_\u00f1_\u65e5_");
    fs::path path = folder / L"config.json";
    ConfigFile file{path.wstring()};
};

TEST_F(ConfigFileTest, ReadsNothingIfThereIsNoFile) {
    const auto text = file.read();
    ASSERT_TRUE(text);
    EXPECT_FALSE(*text);
}

TEST_F(ConfigFileTest, ReadsTheExactBytes) {
    const std::string bytes("a\r\n\0\xFF b", 7);
    put(bytes);
    EXPECT_EQ(file.read().value(), bytes);
    put("");
    EXPECT_EQ(file.read().value(), "");
}

TEST_F(ConfigFileTest, WritesANewFileAndReplacesAnOldOne) {
    EXPECT_TRUE(file.write("one, a longer text\n"));
    EXPECT_EQ(content(path), "one, a longer text\n");
    EXPECT_TRUE(file.write("two"));
    EXPECT_EQ(content(path), "two");
    EXPECT_EQ(files(), 1);  // no temporary file is left
}

TEST_F(ConfigFileTest, ReplacesATemporaryFileLeftByAnInterruption) {
    std::ofstream(folder / L"config.json.tmp") << "half";
    EXPECT_TRUE(file.write("new"));
    EXPECT_EQ(content(path), "new");
    EXPECT_EQ(files(), 1);
}

TEST_F(ConfigFileTest, KeepsTheOldFileIfItCannotWrite) {
    put("old");
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY);
    const Result result = file.write("new");
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), static_cast<ErrorCode>(ERROR_ACCESS_DENIED));
    EXPECT_EQ(content(path), "old");
    EXPECT_EQ(files(), 1);
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
}

TEST_F(ConfigFileTest, ReportsAMissingFolder) {
    ConfigFile missing((folder / L"none" / L"config.json").wstring());
    EXPECT_EQ(missing.write("x"), Result(std::unexpected<ErrorCode>(ERROR_PATH_NOT_FOUND)));
}

TEST_F(ConfigFileTest, ReportsAFileInUse) {
    put("old");
    HANDLE other = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    ASSERT_NE(other, INVALID_HANDLE_VALUE);
    EXPECT_EQ(file.read().error(), static_cast<ErrorCode>(ERROR_SHARING_VIOLATION));
    EXPECT_FALSE(file.write("new"));
    CloseHandle(other);
    EXPECT_EQ(content(path), "old");
}

TEST_F(ConfigFileTest, KeepsTheLastDamagedFile) {
    for (const char* text : {"first", "second"}) {
        put(text);
        EXPECT_TRUE(file.keep_copy());
        EXPECT_EQ(content(folder / L"config.json.damaged"), text);
        EXPECT_EQ(content(path), text);
    }
}

TEST(ConfigFile, IsNextToTheProgram) {
    const fs::path program = executable_path();
    EXPECT_EQ(program.filename(), L"platform_test.exe");
    EXPECT_TRUE(fs::exists(program));
}

// Registry, in a key of its own.

class RunEntryTest : public testing::Test {
protected:
    void SetUp() override {
        HKEY created = nullptr;
        ASSERT_EQ(RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &created, nullptr), 0);
        RegCloseKey(created);
    }
    void TearDown() override { RegDeleteKeyW(HKEY_CURRENT_USER, key.c_str()); }

    std::wstring value() {
        wchar_t text[512]{};
        DWORD size = sizeof text;
        if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"OpenAlive", RRF_RT_REG_SZ, nullptr, text, &size) != 0)
            return L"(none)";
        return text;
    }

    std::wstring key = L"Software\\" + unique_name(L"OpenAliveTest_");
    RunEntry entry{key, L"C:\\new folder\\openalive.exe"};
};

TEST_F(RunEntryTest, WritesTheQuotedPathAndRemovesIt) {
    EXPECT_TRUE(entry.set(true));
    EXPECT_EQ(value(), L"\"C:\\new folder\\openalive.exe\"");
    EXPECT_TRUE(entry.set(false));
    EXPECT_EQ(value(), L"(none)");
    EXPECT_TRUE(entry.set(false));  // nothing to remove is fine
}

TEST_F(RunEntryTest, ReportsAnError) {
    RunEntry missing(key + L"_none", L"x");
    EXPECT_EQ(missing.set(true), Result(std::unexpected<ErrorCode>(ERROR_FILE_NOT_FOUND)));
}

TEST_F(RunEntryTest, UpdatesThePathOnlyIfItStartsWithWindows) {  // ADR 0014
    EXPECT_TRUE(entry.update_path());
    EXPECT_EQ(value(), L"(none)");
    EXPECT_TRUE(RunEntry(key, L"C:\\old\\openalive.exe").set(true));
    EXPECT_TRUE(entry.update_path());
    EXPECT_EQ(value(), L"\"C:\\new folder\\openalive.exe\"");
}

// The package of the Microsoft Store (ADR 0029). The tests run without one.

TEST(Package, IsNotOneOutsideTheStore) { EXPECT_EQ(package_family(), L""); }

// A packaged program that starts the portable build may pass it its identity.
TEST(Package, IsOnlyTheOneOfOpenAlive) {
    EXPECT_TRUE(is_store_package(L"opn-build.OpenAlive_08z44e193syam"));
    EXPECT_FALSE(is_store_package(L""));
    EXPECT_FALSE(is_store_package(L"PythonSoftwareFoundation.Python.3.13_qbz5n2kfra8p0"));
    EXPECT_FALSE(is_store_package(L"opn-build.OpenAlive_qbz5n2kfra8p0"));  // another publisher
    EXPECT_FALSE(is_store_package(L"opn-build.OpenAlive"));
}

TEST(Package, KeepsItsFilesInItsOwnFolder) {
    const fs::path path = package_file(L"Test.OpenAlive_abc", L"config.json");
    EXPECT_TRUE(path.is_absolute());
    EXPECT_TRUE(path.wstring().ends_with(L"\\Packages\\Test.OpenAlive_abc\\LocalState\\config.json")) << path;
}

TEST(StartupTask, OnlyWindowsCanUndoWhatTheUserTurnedOff) {
    const Result refused = std::unexpected<ErrorCode>(ERROR_ACCESS_DENIED);
    EXPECT_TRUE(startup_result(StartupState::enabled));
    EXPECT_TRUE(startup_result(StartupState::enabled_by_policy));
    EXPECT_EQ(startup_result(StartupState::disabled), refused);
    EXPECT_EQ(startup_result(StartupState::disabled_by_user), refused);
    EXPECT_EQ(startup_result(StartupState::disabled_by_policy), refused);
}

TEST(StartupTask, ReportsAnErrorWithoutAPackage) {
    StartupTask task;
    EXPECT_FALSE(task.set(true));
    EXPECT_FALSE(task.set(false));
    EXPECT_EQ(task.is_on(), std::nullopt);
}

// Instances

TEST(SingleInstance, OnlyTheFirstOneIsFirst) {
    const std::wstring name = unique_name(L"OpenAliveTest_");
    {
        const SingleInstance first(name.c_str());
        EXPECT_TRUE(first.is_first());
        EXPECT_FALSE(SingleInstance(name.c_str()).is_first());
    }
    EXPECT_TRUE(SingleInstance(name.c_str()).is_first());
}

// A program run as administrator does not let others open its mutex.
TEST(SingleInstance, CountsAMutexThatItMayNotOpen) {
    const std::wstring name = unique_name(L"OpenAliveDenied_");
    SECURITY_DESCRIPTOR descriptor;
    ACL empty;
    InitializeSecurityDescriptor(&descriptor, SECURITY_DESCRIPTOR_REVISION);
    InitializeAcl(&empty, sizeof empty, ACL_REVISION);
    SetSecurityDescriptorDacl(&descriptor, TRUE, &empty, FALSE);
    SECURITY_ATTRIBUTES attributes{sizeof attributes, &descriptor, FALSE};
    const Handle other(CreateMutexW(&attributes, FALSE, name.c_str()));
    ASSERT_TRUE(other);
    EXPECT_FALSE(SingleInstance(name.c_str()).is_first());
}

TEST(SingleInstance, AsksTheRunningOneToShowItself) {
    const std::wstring name = unique_name(L"OpenAliveWindow_");
    EXPECT_FALSE(show_running_instance(name.c_str(), 0));

    static UINT received;
    received = 0;
    std::thread running([&] {
        Sleep(200);  // still starting
        WNDCLASSW type{};
        type.lpfnWndProc = [](HWND window, UINT message, WPARAM w, LPARAM l) {
            if (message == show_window_message()) {
                received = message;
                PostQuitMessage(0);
            }
            return DefWindowProcW(window, message, w, l);
        };
        type.lpszClassName = name.c_str();
        RegisterClassW(&type);
        HWND window = CreateWindowW(name.c_str(), L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr);
        SetTimer(window, 1, 5000, [](HWND, UINT, UINT_PTR, DWORD) { PostQuitMessage(1); });
        MSG message;
        while (GetMessageW(&message, nullptr, 0, 0) > 0) DispatchMessageW(&message);
        DestroyWindow(window);
    });
    EXPECT_TRUE(show_running_instance(name.c_str()));
    running.join();
    EXPECT_NE(received, 0u);
}

// Input events, never sent.

TEST(InputEvents, MoveIsRelative) {
    const INPUT event = move_event(-25, 500);
    EXPECT_EQ(event.type, static_cast<DWORD>(INPUT_MOUSE));
    EXPECT_EQ(event.mi.dx, -25);
    EXPECT_EQ(event.mi.dy, 500);
    EXPECT_EQ(event.mi.dwFlags, static_cast<DWORD>(MOUSEEVENTF_MOVE));
}

// How Windows turns the 65536 steps of an absolute move into a pixel.
LONG pixel_of(LONG step, LONG first, LONG end) { return first + static_cast<LONG>(static_cast<std::int64_t>(step) * (end - first) / 65536); }

TEST(InputEvents, AbsoluteMoveCoversTheWholeDesktop) {  // ADR 0030
    const INPUT event = move_to_event({960, 0}, {0, 0, 1920, 1080});
    EXPECT_EQ(event.type, static_cast<DWORD>(INPUT_MOUSE));
    EXPECT_EQ(event.mi.dwFlags, static_cast<DWORD>(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK));
    EXPECT_EQ(event.mi.dx, 32785);  // the middle of the pixel, 960.5 of 1920
    EXPECT_EQ(event.mi.dy, 30);     // 0.5 of 1080
}

TEST(InputEvents, AbsoluteMoveReachesEveryPixel) {
    const RECT desktops[] = {{0, 0, 1920, 1080},      {0, 0, 1366, 768},          {-1366, 0, 1366, 768},
                             {-2560, -1440, 3840, 2160}, {-1080, -420, 1920, 1500}, {-7680, -4320, 7680, 4320}};
    for (const RECT& desktop : desktops) {
        for (LONG x = desktop.left; x < desktop.right; ++x) {
            const LONG step = move_to_event({x, desktop.top}, desktop).mi.dx;
            ASSERT_EQ(pixel_of(step, desktop.left, desktop.right), x) << desktop.left << " " << desktop.right;
        }
        for (LONG y = desktop.top; y < desktop.bottom; ++y) {
            const LONG step = move_to_event({desktop.left, y}, desktop).mi.dy;
            ASSERT_EQ(pixel_of(step, desktop.top, desktop.bottom), y) << desktop.top << " " << desktop.bottom;
        }
    }
}

TEST(InputEvents, AbsoluteMoveStopsAtTheEdges) {
    const RECT desktop{-1366, -200, 1366, 768};
    const auto same = [&](Position outside, Position edge) {
        const INPUT a = move_to_event(outside, desktop);
        const INPUT b = move_to_event(edge, desktop);
        EXPECT_EQ(a.mi.dx, b.mi.dx) << outside.x;
        EXPECT_EQ(a.mi.dy, b.mi.dy) << outside.y;
        EXPECT_GE(a.mi.dx, 0);
        EXPECT_LE(a.mi.dx, 65535);
        EXPECT_GE(a.mi.dy, 0);
        EXPECT_LE(a.mi.dy, 65535);
    };
    same({-1367, -201}, {-1366, -200});
    same({-1866, 100}, {-1366, 100});
    same({1366, 768}, {1365, 767});
    same({1865, 1267}, {1365, 767});
}

TEST(InputEvents, TapsLockKeysTwice) {
    const struct {
        Key key;
        WORD code;
        std::size_t taps;
    } cases[] = {{Key::shift, 0x10, 1}, {Key::ctrl, 0x11, 1},        {Key::alt, 0x12, 1},      {Key::f13, 0x7C, 1},
                 {Key::f14, 0x7D, 1},   {Key::f15, 0x7E, 1},         {Key::f16, 0x7F, 1},      {Key::scroll_lock, 0x91, 2},
                 {Key::num_lock, 0x90, 2}, {Key::caps_lock, 0x14, 2}};
    for (const auto& c : cases) {
        const auto events = key_events(c.key);
        ASSERT_EQ(events.size(), c.taps * 2) << c.code;
        for (std::size_t i = 0; i < events.size(); ++i) {
            EXPECT_EQ(events[i].type, static_cast<DWORD>(INPUT_KEYBOARD));
            EXPECT_EQ(events[i].ki.wVk, c.code);
            EXPECT_EQ(events[i].ki.wScan, 0);
            EXPECT_EQ(events[i].ki.dwFlags, i % 2 ? static_cast<DWORD>(KEYEVENTF_KEYUP) : 0u);
        }
    }
}

std::vector<std::vector<INPUT>> sent;
std::vector<UINT> accepted;  // answers of the fake system, then everything

UINT WINAPI fake_send(UINT count, INPUT* events, int size) {
    EXPECT_EQ(size, static_cast<int>(sizeof(INPUT)));
    sent.emplace_back(events, events + count);
    const UINT answer = accepted.size() >= sent.size() ? accepted[sent.size() - 1] : count;
    SetLastError(answer < count ? 5 : 0);
    return answer;
}

struct SendTest : testing::Test {
    void SetUp() override { sent.clear(), accepted.clear(); }
    SystemInput input{fake_send};
};

TEST_F(SendTest, SendsAKeyInOneCall) {
    EXPECT_TRUE(input.tap(Key::caps_lock));
    ASSERT_EQ(sent.size(), 1u);
    EXPECT_EQ(sent[0].size(), 4u);
}

TEST_F(SendTest, ReportsRefusedInput) {
    accepted = {0, 0};
    EXPECT_EQ(input.move_by(1, 1), Result(std::unexpected(5u)));
    EXPECT_EQ(input.tap(Key::shift), Result(std::unexpected(5u)));
    EXPECT_EQ(sent.size(), 2u);  // nothing to release
}

TEST_F(SendTest, MovesToThePositionPlusTheDistance) {  // ADR 0030
    struct At : SystemInput {
        At() : SystemInput(fake_send) {}
        std::optional<Position> cursor() override { return position; }
        std::optional<Position> position;
    } at;
    const int left = GetSystemMetrics(SM_XVIRTUALSCREEN), top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const RECT desktop{left, top, left + GetSystemMetrics(SM_CXVIRTUALSCREEN), top + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    at.position = Position{left + 200, top + 100};
    EXPECT_TRUE(at.move_by(25, -25));
    ASSERT_EQ(sent.size(), 1u);
    ASSERT_EQ(sent[0].size(), 1u);
    const INPUT expected = move_to_event({left + 225, top + 75}, desktop);
    EXPECT_EQ(sent[0][0].mi.dwFlags, expected.mi.dwFlags);
    EXPECT_EQ(sent[0][0].mi.dx, expected.mi.dx);
    EXPECT_EQ(sent[0][0].mi.dy, expected.mi.dy);

    at.position.reset();  // then the relative one, as before
    EXPECT_TRUE(at.move_by(25, -25));
    ASSERT_EQ(sent.size(), 2u);
    EXPECT_EQ(sent[1][0].mi.dwFlags, static_cast<DWORD>(MOUSEEVENTF_MOVE));
    EXPECT_EQ(sent[1][0].mi.dx, 25);
    EXPECT_EQ(sent[1][0].mi.dy, -25);
}

// ADR 0006: no key stays down. Also, no lock stays changed (ADR 0005).
TEST_F(SendTest, CompletesAKeySentOnlyInPart) {
    for (const UINT part : {1u, 2u, 3u}) {
        SetUp();
        accepted = {part};
        EXPECT_EQ(input.tap(Key::num_lock), Result(std::unexpected(5u)));
        ASSERT_EQ(sent.size(), 2u);
        ASSERT_EQ(sent[1].size(), 4 - part);
        EXPECT_EQ(sent[1][0].ki.dwFlags, sent[0][part].ki.dwFlags);
        EXPECT_EQ(sent[1].back().ki.dwFlags, static_cast<DWORD>(KEYEVENTF_KEYUP));
    }
}

TEST(SystemInput, ReadsTheDesktop) {
    SystemInput input(fake_send);
    const auto idle = input.since_last_input();
    ASSERT_TRUE(idle);
    EXPECT_GE(*idle, 0s);
    EXPECT_TRUE(input.cursor());
    EXPECT_TRUE(input.session_locked());
}

// Clock

TEST(SystemClock, AgreesWithTheLocalTime) {
    SystemClock clock;
    SYSTEMTIME now;
    GetLocalTime(&now);
    const int minute = clock.minute_of_day();
    EXPECT_LE((minute - (now.wHour * 60 + now.wMinute) + 1440) % 1440, 1);
    const Duration since_midnight = -clock.until(0, 0);
    const Duration expected = std::chrono::seconds{local_time_of_day()};
    EXPECT_LT(std::chrono::abs(since_midnight - expected), 2s);  // except on a day with a clock change
}

TEST(SystemClock, CountsDaysAndMinutes) {
    SystemClock clock;
    const Duration noon = clock.until(0, 720);
    EXPECT_LT(std::chrono::abs(clock.until(0, 721) - noon - 1min), 1s);
    const Duration day = clock.until(1, 720) - noon;
    EXPECT_GE(day, 23h - 1s);
    EXPECT_LE(day, 25h + 1s);
    EXPECT_LT(std::chrono::abs(clock.until(0, 1440) - clock.until(1, 0)), 1s);
}

TEST(SystemClock, PausesForTheTimeAsked) {
    SystemClock clock;
    const Duration start = clock.monotonic();
    clock.pause(80ms);
    const Duration passed = clock.monotonic() - start;
    EXPECT_GE(passed, 79ms);
    EXPECT_LT(passed, 120ms);
}

// Hidden window. Shows a tray icon for a moment.

TEST(HostWindow, PassesOnWhatItReceives) {
    std::vector<TrayCommand> commands;
    std::vector<EngineEvent> events;
    int changes = 0;
    HostWindow host(L"OpenAliveHostTest", {.command = [&](TrayCommand c) { commands.push_back(c); },
                                           .engine = [&](const EngineEvent& e) { events.push_back(e); },
                                           .conditions_changed = [&] { ++changes; }});
    const auto send = [&](UINT message, WPARAM w = 0, LPARAM l = 0) { SendMessageW(host.handle(), message, w, l); };

    send(WM_TIMECHANGE);
    send(WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC);
    send(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK);
    send(WM_WTSSESSION_CHANGE, WTS_SESSION_UNLOCK);
    EXPECT_EQ(changes, 4);
    send(WM_POWERBROADCAST, PBT_APMSUSPEND);
    send(WM_WTSSESSION_CHANGE, WTS_SESSION_LOGON);
    EXPECT_EQ(changes, 4);

    send(HostWindow::kTrayMessage, 1, WM_LBUTTONDOWN);
    send(HostWindow::kTrayMessage, 1, NIN_KEYSELECT);  // ADR 0015
    send(show_window_message());                       // ADR 0011
    send(HostWindow::kTrayMessage, 1, WM_MOUSEMOVE);
    EXPECT_EQ(commands, std::vector(3, TrayCommand::show));

    const PostedEvent event = encode(StatusChanged{Status::lunch});
    send(HostWindow::kEngineMessage, event.wparam, event.lparam);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(std::get<StatusChanged>(events[0]).status, Status::lunch);
}

// Tray

// ADR 0023: the menu says the status, and what the click on the toggle will do.
TEST(Tray, SaysTheStatusAndWhatTheToggleDoes) {
    HostWindow host(L"OpenAliveHostTest", {.command = [](TrayCommand) {}, .engine = [](const EngineEvent&) {},
                                           .conditions_changed = [] {}});
    Tray& tray = host.tray();
    const Theme theme = current_theme(ThemeChoice::light);
    tray.update(Lang::es, Status::active, theme);
    EXPECT_EQ(tray.header(), L"OpenAlive \u00b7 Activo");
    EXPECT_EQ(tray.toggle_label(), L"Desactivar");
    EXPECT_EQ(tray.tooltip(), L"OpenAlive " OA_VERSION_WSTR L" \u2014 Activo");
    const HICON active = tray.icon();
    tray.update(Lang::es, Status::outside_hours, theme);
    EXPECT_EQ(tray.header(), L"OpenAlive \u00b7 Fuera de horario");
    EXPECT_EQ(tray.toggle_label(), L"Desactivar");  // it is still on, waiting for the hours
    const HICON paused = tray.icon();
    tray.update(Lang::en, Status::manual_off, theme);
    EXPECT_EQ(tray.toggle_label(), L"Activate");
    EXPECT_EQ(tray.tooltip(), L"OpenAlive " OA_VERSION_WSTR L" \u2014 Inactive");
    const HICON off = tray.icon();
    EXPECT_NE(active, paused);
    EXPECT_NE(active, off);
    EXPECT_NE(paused, off);
    tray.update(Lang::en, Status::lunch, theme);
    EXPECT_EQ(tray.icon(), paused);

    // Rows of 32 and separators of 9, at least 220 wide, at 96 dpi.
    MEASUREITEMSTRUCT row{.CtlType = ODT_MENU, .itemID = static_cast<UINT>(TrayCommand::show)};
    ASSERT_TRUE(tray.measure(row));
    EXPECT_GE(row.itemWidth, 220u);
    EXPECT_EQ(row.itemHeight, 32u);
    MEASUREITEMSTRUCT line{.CtlType = ODT_MENU, .itemID = 11};
    ASSERT_TRUE(tray.measure(line));
    EXPECT_EQ(line.itemHeight, 9u);
}

// ADR 0025
TEST(Tray, OffersTheNewVersion) {
    std::vector<TrayCommand> commands;
    HostWindow host(L"OpenAliveHostTest", {.command = [&](TrayCommand c) { commands.push_back(c); },
                                           .engine = [](const EngineEvent&) {}, .conditions_changed = [] {}});
    Tray& tray = host.tray();
    const auto click = [&] { SendMessageW(host.handle(), HostWindow::kTrayMessage, 1, NIN_BALLOONUSERCLICK); };
    tray.update(Lang::es, Status::manual_off, current_theme(ThemeChoice::light));
    EXPECT_EQ(tray.download_label(), L"");
    EXPECT_FALSE(tray.notify_update());
    tray.offer("v2.1.0");
    EXPECT_EQ(tray.download_label(), L"Descargar v2.1.0");
    click();
    EXPECT_TRUE(commands.empty());
    if (tray.is_present() && tray.notify_update()) {
        click();
        EXPECT_EQ(commands, std::vector{TrayCommand::download});
        tray.show_hint();  // a click on this one opens nothing
        click();
        EXPECT_EQ(commands.size(), 1u);
    }
    tray.offer("");
    EXPECT_EQ(tray.download_label(), L"");
}

struct Answers {
    int count = 0, due = 0;
    HostWindow host{L"OpenAliveHostTest", {.command = [](TrayCommand) {}, .engine = [](const EngineEvent&) {},
                                           .conditions_changed = [] {}, .update_answered = [this] { ++count; },
                                           .update_due = [this] { ++due; }}};
    void pump(const int& until) {
        const ULONGLONG end = GetTickCount64() + 5000;
        for (MSG message; until == 0 && GetTickCount64() < end; Sleep(5))
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
    }
};

TEST(UpdateCheck, PostsTheAnswerOfTheOtherThread) {
    const DWORD here = GetCurrentThreadId();
    for (const std::optional<std::string>& body : {std::optional<std::string>{"{}"}, std::optional<std::string>{}}) {
        Answers answers;
        std::atomic<bool> elsewhere = false;
        UpdateCheck check([&] { elsewhere = GetCurrentThreadId() != here; return body; }, answers.host.handle(), HostWindow::kUpdateMessage);
        ASSERT_TRUE(check.start());
        answers.pump(answers.count);
        EXPECT_EQ(answers.count, 1);
        EXPECT_TRUE(elsewhere);
        EXPECT_EQ(check.take(), body);
        EXPECT_FALSE(check.take());
    }
    Answers answers;
    UpdateCheck check([]() -> std::optional<std::string> { throw std::runtime_error("x"); }, answers.host.handle(), HostWindow::kUpdateMessage);
    ASSERT_TRUE(check.start());
    answers.pump(answers.count);
    EXPECT_FALSE(check.take());
}

TEST(UpdateCheck, DoesNotDelayTheExit) {
    const std::shared_ptr<void> go(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    const std::shared_ptr<void> done(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    const ULONGLONG start = GetTickCount64();
    {
        Answers answers;
        UpdateCheck check([go, done]() -> std::optional<std::string> { WaitForSingleObject(go.get(), 5000); SetEvent(done.get()); return "{}"; },
                          answers.host.handle(), HostWindow::kUpdateMessage);
        ASSERT_TRUE(check.start());
    }
    EXPECT_LT(GetTickCount64() - start, 1000u);
    SetEvent(go.get());  // it ends without anyone left
    EXPECT_EQ(WaitForSingleObject(done.get(), 5000), WAIT_OBJECT_0);
}

TEST(HostWindow, TellsOnceWhenTheUpdateIsDue) {
    Answers answers;
    answers.host.wait_for_update(10);
    answers.pump(answers.due);
    EXPECT_EQ(answers.due, 1);
    EXPECT_FALSE(KillTimer(answers.host.handle(), 1));
    answers.host.wait_for_update(60'000);
    answers.host.wait_for_update(0);
    EXPECT_FALSE(KillTimer(answers.host.handle(), 1));
}

TEST(Tray, MenuOpensAtThePointerOrAtTheIcon) {  // ADR 0015
    const RECT icon{100, 200, 124, 240};
    const auto at = [&](POINT pointer, const RECT* rect) {
        const POINT p = menu_position(pointer, rect);
        return std::pair(p.x, p.y);
    };
    EXPECT_EQ(at({110, 210}, &icon), std::pair(110L, 210L));
    EXPECT_EQ(at({5, 5}, &icon), std::pair(112L, 200L));
    EXPECT_EQ(at({5, 5}, nullptr), std::pair(5L, 5L));
}

}  // namespace
