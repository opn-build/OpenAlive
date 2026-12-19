#pragma once
#include "core/settings_store.hpp"

struct FakeStorage : oa::SettingsStorage {
    std::expected<std::optional<std::string>, oa::ErrorCode> read() override {
        if (read_error) return std::unexpected(*read_error);
        return text;
    }
    oa::Result write(std::string_view new_text) override {
        if (write_result) text = new_text;
        return write_result;
    }
    oa::Result keep_copy() override {
        if (copy_result) copy = text;
        return copy_result;
    }

    std::optional<std::string> text;
    std::optional<std::string> copy;
    std::optional<oa::ErrorCode> read_error;
    oa::Result write_result;
    oa::Result copy_result;
};
