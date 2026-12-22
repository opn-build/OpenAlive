#include "core/update.hpp"

#include <gtest/gtest.h>

namespace {

using namespace oa;

constexpr std::int64_t kNow = 1'800'000'000;
constexpr std::int64_t kDay = 24 * 60 * 60;

std::string release(std::string_view tag) {
    return R"({"tag_name":")" + std::string(tag) + R"(","html_url":"https://github.com/opn-build/OpenAlive/releases/tag/)" +
           std::string(tag) + R"(","draft":false,"prerelease":false,"assets":[{"tag_name":"x"}]})";
}

TEST(Update, ComparesVersionsByNumber) {
    EXPECT_TRUE(is_newer("2.0.0", "v2.0.1"));
    EXPECT_TRUE(is_newer("2.9.0", "v2.10.0"));
    EXPECT_TRUE(is_newer("2.0.0", "v2.0.0.1"));
    EXPECT_FALSE(is_newer("2.0.0", "v2.0.0"));
    EXPECT_FALSE(is_newer("2.0.0", "v2.0"));
    EXPECT_FALSE(is_newer("2.0.0", "v1.3.0"));
    for (const char* tag : {"", "v", "v2..1", "v3.0.0-beta", "v3.0.", "3 0", "vv3", "v-3", "v99999999999999999999"})
        EXPECT_FALSE(is_newer("2.0.0", tag)) << tag;
    EXPECT_FALSE(is_newer("2.0.0-dev", "v3.0.0"));
}

TEST(Update, ReadsOnlyFinalReleasesOfThisRepository) {
    const auto found = parse_release(release("v2.1.0"));
    ASSERT_TRUE(found);
    EXPECT_EQ(found->tag, "v2.1.0");
    EXPECT_EQ(found->url, "https://github.com/opn-build/OpenAlive/releases/tag/v2.1.0");
    for (const char* body :
         {"", "[]", "<html>", R"({"message":"API rate limit exceeded"})", R"({"tag_name":"v3.0.0"})",
          R"({"tag_name":"v3.0.0","html_url":"https://github.com/opn-build/OpenAlive/releases/tag/v3.0.0","draft":true})",
          R"({"tag_name":"v3.0.0","html_url":"https://github.com/opn-build/OpenAlive/releases/tag/v3.0.0","prerelease":true})",
          R"({"tag_name":"v3.0.0","html_url":"https://github.com/other/OpenAlive/releases/tag/v3.0.0"})",
          R"({"tag_name":"v3.0.0","html_url":"https://github.com.example.org/opn-build/OpenAlive/releases/"})",
          R"({"tag_name":"v3.0.0","html_url":"file:///C:/x.exe"})",
          R"({"tag_name":"beta","html_url":"https://github.com/opn-build/OpenAlive/releases/tag/beta"})"})
        EXPECT_FALSE(parse_release(body)) << body;
}

struct Notice : testing::Test {
    Settings settings;
    UpdateNotice notice{"2.0.0", kNow};
    Notice() { settings.update_check = true; }
    UpdateNotice::Step at(std::int64_t now, Status status = Status::manual_off) { return notice.next(settings, status, now); }
};

TEST_F(Notice, DoesNothingWhenItIsOff) {
    settings.update_check = false;
    const auto step = at(kNow + 10 * kDay);
    EXPECT_FALSE(step.check || step.notify || step.again);
}

TEST_F(Notice, WaitsAMinuteAfterTheStartAndADayAfterAnAnswer) {
    EXPECT_FALSE(at(kNow).check);
    EXPECT_EQ(at(kNow).again, 60);
    EXPECT_TRUE(at(kNow + 60).check);
    EXPECT_FALSE(at(kNow + 61).check);  // already asking
    notice.finish(settings, release("v2.0.0"), kNow + 62);
    EXPECT_EQ(settings.update_checked, kNow + 62);
    EXPECT_FALSE(notice.available());
    EXPECT_FALSE(at(kNow + 63).check);
    EXPECT_EQ(at(kNow + 63).again, kDay - 1);
    EXPECT_TRUE(at(kNow + 62 + kDay).check);
}

TEST_F(Notice, RemembersTheLastAnswerInTheNextRun) {
    settings.update_checked = kNow - 100;
    EXPECT_FALSE(at(kNow + 60).check);
    EXPECT_EQ(at(kNow).again, kDay - 100);
    settings.update_checked = kNow + 5 * kDay;  // the clock went back
    EXPECT_TRUE(at(kNow + 60).check);
}

TEST_F(Notice, TriesAgainAnHourAfterAFailure) {
    for (const std::optional<std::string> failed : {std::optional<std::string>{}, std::optional<std::string>{"<html>"}}) {
        UpdateNotice fresh("2.0.0", kNow);
        EXPECT_TRUE(fresh.next(settings, Status::lunch, kNow + 60).check);
        fresh.finish(settings, failed, kNow + 70);
        EXPECT_EQ(settings.update_checked, 0);
        EXPECT_EQ(fresh.next(settings, Status::lunch, kNow + 71).again, 3599);
        EXPECT_TRUE(fresh.next(settings, Status::lunch, kNow + 70 + 3600).check);
    }
}

TEST_F(Notice, AsksAtOnceWhenTurnedOnButNotTwiceADay) {
    notice.turned_on();
    EXPECT_TRUE(at(kNow).check);
    notice.finish(settings, release("v2.0.0"), kNow);
    notice.turned_on();
    EXPECT_FALSE(at(kNow + 5).check);
}

// The main function goes first.
TEST_F(Notice, NeverAsksNorTellsWhileActive) {
    const auto busy = at(kNow + 10 * kDay, Status::active);
    EXPECT_FALSE(busy.check || busy.notify || busy.again);
    for (const Status status : {Status::manual_off, Status::lunch, Status::outside_hours}) {
        UpdateNotice fresh("2.0.0", kNow);
        EXPECT_TRUE(fresh.next(settings, status, kNow + 10 * kDay).check);
    }
    // It became active while asking: the answer is kept and the notice waits.
    EXPECT_TRUE(at(kNow + 60).check);
    notice.finish(settings, release("v2.1.0"), kNow + 61);
    EXPECT_FALSE(at(kNow + 61, Status::active).notify);
    EXPECT_EQ(at(kNow + 90, Status::lunch).notify, "v2.1.0");
}

TEST_F(Notice, TellsOnceForEachVersion) {
    EXPECT_TRUE(at(kNow + 60).check);
    notice.finish(settings, release("v2.1.0"), kNow + 61);
    ASSERT_TRUE(notice.available());
    EXPECT_EQ(notice.available()->tag, "v2.1.0");
    EXPECT_EQ(at(kNow + 61).notify, "v2.1.0");
    settings.update_notified = "v2.1.0";
    EXPECT_FALSE(at(kNow + 62).notify);
    EXPECT_TRUE(at(kNow + 61 + kDay).check);
    notice.finish(settings, release("v2.2.0"), kNow + 62 + kDay);
    EXPECT_EQ(at(kNow + 62 + kDay).notify, "v2.2.0");
}

TEST_F(Notice, DropsTheAnswerIfTurnedOffMeanwhile) {
    EXPECT_TRUE(at(kNow + 60).check);
    settings.update_check = false;
    notice.finish(settings, release("v2.1.0"), kNow + 61);
    EXPECT_FALSE(notice.available());
    EXPECT_EQ(settings.update_checked, 0);
}

// The menu keeps the item after a restart, without asking again.
TEST_F(Notice, KnowsTheVersionItToldAboutInTheLastRun) {
    settings.update_notified = "v2.1.0";
    settings.update_checked = kNow - 5;
    notice.recall(settings);
    ASSERT_TRUE(notice.available());
    EXPECT_EQ(notice.available()->url, "https://github.com/opn-build/OpenAlive/releases/tag/v2.1.0");
    for (const char* old : {"v2.0.0", "v1.9.9", "", "x/../y"}) {
        UpdateNotice fresh("2.0.0", kNow);
        settings.update_notified = old;
        fresh.recall(settings);
        EXPECT_FALSE(fresh.available()) << old;
    }
}

}  // namespace
