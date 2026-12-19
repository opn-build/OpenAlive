#include "tests/fake_storage.hpp"

#include <gtest/gtest.h>

namespace {

using oa::Settings;
using oa::SettingsStore;

TEST(SettingsStore, LoadsAndSaves) {
    FakeStorage storage;
    SettingsStore store(storage);
    EXPECT_EQ(store.load(), Settings{});
    Settings settings;
    settings.mouse_move_pixels = 7;
    EXPECT_TRUE(store.save(settings));
    EXPECT_EQ(SettingsStore(storage).load(), settings);
    EXPECT_FALSE(storage.copy);
}

TEST(SettingsStore, ReplacesInvalidValuesOnLoad) {  // ADR 0009
    FakeStorage storage;
    storage.text = R"({"mouse_move_pixels":0})";
    EXPECT_EQ(SettingsStore(storage).load(), Settings{});
}

TEST(SettingsStore, KeepsOneCopyOfADamagedFile) {
    for (const char* damaged : {"{\"language\":\"es\",}", "[]", "\xFF\xFE{"}) {
        FakeStorage storage;
        storage.text = damaged;
        SettingsStore store(storage);
        EXPECT_EQ(store.load(), Settings{});
        EXPECT_FALSE(storage.copy);  // loading changes nothing
        EXPECT_TRUE(store.save({}));
        EXPECT_EQ(storage.copy, damaged);
        EXPECT_TRUE(store.save({}));
        EXPECT_EQ(storage.copy, damaged);
    }
}

TEST(SettingsStore, DoesNotCopyFilesThatItCanRead) {
    for (const char* text : {"{}", "{\"language\":5}", "\xEF\xBB\xBF{}", "", " \r\n"}) {
        FakeStorage storage;
        storage.text = text;
        SettingsStore store(storage);
        store.load();
        EXPECT_TRUE(store.save({}));
        EXPECT_FALSE(storage.copy) << text;
    }
}

TEST(SettingsStore, CopiesAFileThatCouldNotBeRead) {
    FakeStorage storage;
    storage.text = "{\"language\":\"es\"}";
    storage.read_error = 32;
    SettingsStore store(storage);
    EXPECT_EQ(store.load(), Settings{});
    EXPECT_TRUE(store.save({}));
    EXPECT_EQ(storage.copy, "{\"language\":\"es\"}");
}

TEST(SettingsStore, DoesNotOverwriteWithoutTheCopy) {
    FakeStorage storage;
    storage.text = "{";
    storage.copy_result = std::unexpected(5u);
    SettingsStore store(storage);
    store.load();
    EXPECT_EQ(store.save({}), oa::Result(std::unexpected(5u)));
    EXPECT_EQ(storage.text, "{");
    storage.copy_result = {};
    EXPECT_TRUE(store.save({}));
    EXPECT_EQ(storage.copy, "{");
}

}  // namespace
