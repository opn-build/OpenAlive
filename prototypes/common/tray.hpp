#pragma once
#include "messages.hpp"
#include "raii.hpp"

#include <array>

namespace oa {

class Tray {
public:
    explicit Tray(HWND window);
    ~Tray();
    Tray(const Tray&) = delete;
    Tray& operator=(const Tray&) = delete;

    void update(Status status);
    void add();  // also after Explorer restarts
    bool present() const { return present_; }
    int menu();  // 0, or one of the commands below

    static constexpr int kShow = 1, kToggle = 2, kExit = 3;

private:
    void send(DWORD message);

    HWND window_;
    std::array<Icon, 3> icons_;
    Status status_ = Status::manual_off;
    bool present_ = false;
};

}  // namespace oa
