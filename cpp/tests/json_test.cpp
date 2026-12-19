#include "core/json.hpp"

#include <gtest/gtest.h>

#include <limits>

using namespace std::string_literals;
using oa::json::append_string;
using oa::json::parse_object;
using oa::json::Value;

namespace {

bool valid(std::string_view text) { return parse_object(text).has_value(); }
std::optional<std::string> decoded(std::string_view raw) { return Value{raw}.as_string(); }
std::string quoted(std::string_view text) {
    std::string out;
    append_string(out, text);
    return out;
}

TEST(Json, KeepsMembersInFileOrderWithRepeats) {
    const auto members = parse_object(" {\"b\": 1 , \"a\":\"x\",\r\n\t\"b\":[1,{\"c\":2}]} ");
    ASSERT_TRUE(members);
    ASSERT_EQ(members->size(), 3u);
    EXPECT_EQ((*members)[0].key, "b");
    EXPECT_EQ((*members)[0].value.raw, "1");
    EXPECT_EQ((*members)[1].key, "a");
    EXPECT_EQ((*members)[1].value.raw, "\"x\"");
    EXPECT_EQ((*members)[2].value.raw, "[1,{\"c\":2}]");
}

TEST(Json, AcceptsEmptyObject) {
    const auto members = parse_object("{ }");
    ASSERT_TRUE(members);
    EXPECT_TRUE(members->empty());
}

TEST(Json, DecodesEscapesInKeys) {
    const auto members = parse_object(R"({"\u006cang":1})");
    ASSERT_TRUE(members);
    EXPECT_EQ(members->front().key, "lang");
}

TEST(Json, RejectsBrokenText) {
    for (const std::string& text : {
             ""s, " "s, "{"s, "}"s, "{]"s, "{\"a\"}"s, "{\"a\":}"s, "{\"a\":1,}"s, "{,}"s,
             "{\"a\":1 \"b\":2}"s, "{a:1}"s, "{'a':1}"s, "{\"a\":1}x"s, "{\"a\":1}{}"s,
             "{\"a\":[1,]}"s, "{\"a\":[1}"s, "{\"a\":[}"s, "{\"a\":tru}"s, "{\"a\":TRUE}"s,
             "{\"a\":\"x}"s, "{\"a\":\"\n\"}"s, "{\"a\":\"\\x\"}"s, "{\"a\":\"\\u12g4\"}"s,
             "{\"a\":\"\\"s, "{\"a\":1}\0"s, "// c\n{}"s, "\xEF\xBB\xBF{}"s}) {
        EXPECT_FALSE(valid(text)) << text;
    }
}

TEST(Json, RejectsRootThatIsNotAnObject) {
    for (const char* text : {"1", "null", "\"a\"", "[]", "[{\"a\":1}]"}) EXPECT_FALSE(valid(text)) << text;
}

TEST(Json, ChecksNumberSyntax) {
    for (const char* n : {"0", "-0", "10", "1.5", "-1.50", "1e5", "1E+5", "1.5e-05"})
        EXPECT_TRUE(valid("{\"a\":"s + n + "}")) << n;
    for (const char* n : {"01", "-", "+1", ".5", "1.", "1e", "1e+", "0x1", "-a", "NaN"})
        EXPECT_FALSE(valid("{\"a\":"s + n + "}")) << n;
}

TEST(Json, LimitsNesting) {
    const auto nested = [](int depth) {
        return "{\"a\":" + std::string(depth, '[') + std::string(depth, ']') + "}";
    };
    EXPECT_TRUE(valid(nested(9999)));
    EXPECT_FALSE(valid(nested(10000)));
}

TEST(Json, ReadsBooleans) {
    EXPECT_EQ(Value{"true"}.as_bool(), true);
    EXPECT_EQ(Value{"false"}.as_bool(), false);
    for (const char* raw : {"null", "1", "\"true\"", "[]"}) EXPECT_FALSE(Value{raw}.as_bool()) << raw;
}

TEST(Json, ReadsIntegers) {
    using Limits = std::numeric_limits<std::int64_t>;
    EXPECT_EQ(Value{"25"}.as_integer(), 25);
    EXPECT_EQ(Value{"-0"}.as_integer(), 0);
    EXPECT_EQ(Value{"9223372036854775807"}.as_integer(), Limits::max());
    EXPECT_EQ(Value{"-9223372036854775808"}.as_integer(), Limits::min());
    for (const char* raw : {"9223372036854775808", "2.0", "1e2", "\"1\"", "true", "null", "{}"})
        EXPECT_FALSE(Value{raw}.as_integer()) << raw;
}

TEST(Json, DecodesStrings) {
    EXPECT_EQ(decoded(R"("a\"\\\/\b\f\n\r\tz")"), "a\"\\/\b\f\n\r\tz");
    EXPECT_EQ(decoded(R"("\u00e9\u65E5\ud83d\ude00")"), "\u00e9\u65e5\U0001F600");
    EXPECT_EQ(decoded("\"\u65e5\""), "\u65e5");
    for (const char* raw : {"1", "null", "true", "{}"}) EXPECT_FALSE(decoded(raw)) << raw;
}

TEST(Json, ReplacesInvalidCharacters) {
    EXPECT_EQ(decoded(R"("\ud83dx")"), "\uFFFDx");
    EXPECT_EQ(decoded(R"("\ude00")"), "\uFFFD");
    EXPECT_EQ(decoded(R"("\ud83d\u0041")"), "\uFFFDA");
    EXPECT_EQ(decoded("\"a\xFF\xE6\x97z\""), "a\uFFFD\uFFFD\uFFFDz");
    EXPECT_EQ(decoded("\"\xED\xA0\x80\""), "\uFFFD\uFFFD\uFFFD");  // encoded surrogate
    EXPECT_EQ(decoded("\"\xC0\xAF\""), "\uFFFD\uFFFD");            // overlong
}

TEST(Json, WritesStrings) {
    EXPECT_EQ(quoted("08:00"), "\"08:00\"");
    EXPECT_EQ(quoted("\"\\/\n\r\t\b\f\x01\x7F"), "\"\\\"\\\\/\\n\\r\\t\\b\\f\\u0001\x7F\"");
    EXPECT_EQ(quoted("<a>&"), "\"\\u003ca\\u003e\\u0026\"");
    EXPECT_EQ(quoted("\u65e5\u2028\u2029"), "\"\u65e5\\u2028\\u2029\"");
    EXPECT_EQ(quoted("\xFF"), "\"\\ufffd\"");
}

}  // namespace
