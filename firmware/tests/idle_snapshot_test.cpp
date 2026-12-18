#include "stackchan/modifiers/idle_snapshot.h"
#include <cstdio>
using namespace stackchan;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void testOffNeverCaptures()
{
    IdleSnapshot s;
    for (uint32_t t = 0; t < 200000; t += 50) CHECK(!s.tick(false, true, t));
}
static void testFiresAfterInterval()
{
    IdleSnapshot s;
    CHECK(!s.tick(true, true, 1000));
    CHECK(!s.tick(true, true, 30999));
    CHECK(s.tick(true, true, 31000));
    CHECK(s.busy());
}
static void testLeavingIdleResets()
{
    IdleSnapshot s;
    s.tick(true, true, 0);
    CHECK(!s.tick(true, false, 20000));
    CHECK(!s.tick(true, true, 20050));
    CHECK(!s.tick(true, true, 40000));  // 19.95 s since idle returned
    CHECK(s.tick(true, true, 50050));
}
static void testNoSecondWhileBusy()
{
    IdleSnapshot s;
    s.tick(true, true, 0);
    CHECK(s.tick(true, true, 30000));
    for (uint32_t t = 30050; t < 200000; t += 50) CHECK(!s.tick(true, true, t));
    s.finish();
    CHECK(s.tick(true, true, 200000));  // next one right after finish: interval long past
}
static void testReplyWindow()
{
    IdleSnapshot s;
    s.tick(true, true, 0);
    CHECK(!s.replyWanted(30000));  // not started
    s.tick(true, true, 30000);
    CHECK(s.replyWanted(40000));
    CHECK(!s.replyWanted(40001));
    s.finish();
    CHECK(!s.replyWanted(31000));
}
static void testClassifier()
{
    CHECK(classifyGlanceReply("").empty());
    CHECK(classifyGlanceReply("  NOTHING \n").empty());
    CHECK(classifyGlanceReply("nothing.").empty());
    CHECK(classifyGlanceReply("None").empty());
    CHECK(classifyGlanceReply("nothing new").empty());
    CHECK(classifyGlanceReply("skipped").empty());
    CHECK(classifyGlanceReply("{\"success\":true,\"result\":\"Nothing new.\"}").empty());
    CHECK(classifyGlanceReply("Nothing but a cat.") == "Nothing but a cat.");
    CHECK(classifyGlanceReply("{\"success\":false,\"message\":\"x\"}").empty());
    CHECK(classifyGlanceReply("{\"success\":true,\"result\":\"NOTHING\"}").empty());
    CHECK(classifyGlanceReply("{\"success\":true}").empty());
    CHECK(classifyGlanceReply("A cat is on the sofa.") == "A cat is on the sofa.");
    CHECK(classifyGlanceReply("{\"success\":true,\"result\":\"A \\\"red\\\" cup\\non the desk\"}") == "A \"red\" cup on the desk");
    CHECK(classifyGlanceReply("\"Someone waved.\"") == "Someone waved.");
    CHECK(classifyGlanceReply(std::string(1000, 'a')).size() == kGlanceMaxChars);
}
int main()
{
    testOffNeverCaptures();
    testFiresAfterInterval();
    testLeavingIdleResets();
    testNoSecondWhileBusy();
    testReplyWindow();
    testClassifier();
    if (fails == 0) printf("idle_snapshot_test: ok\n");
    return fails ? 1 : 0;
}
