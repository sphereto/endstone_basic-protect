#include "query/time_span.h"
#include "test_framework.h"

using basic_protect::parseTimeSpan;

TEST(timeSpanParsesSingleAndCombinedUnits)
{
    CHECK_EQ(parseTimeSpan("30s").value_or(0), 30);
    CHECK_EQ(parseTimeSpan("90m").value_or(0), 5400);
    CHECK_EQ(parseTimeSpan("2h").value_or(0), 7200);
    CHECK_EQ(parseTimeSpan("1w").value_or(0), 604800);
    CHECK_EQ(parseTimeSpan("3d2h30m10s").value_or(0), 3 * 86400 + 2 * 3600 + 30 * 60 + 10);
}

TEST(timeSpanIgnoresCase)
{
    CHECK_EQ(parseTimeSpan("1D12H").value_or(0), 86400 + 12 * 3600);
}

TEST(timeSpanRejectsBadInput)
{
    CHECK(!parseTimeSpan("").has_value());
    CHECK(!parseTimeSpan("30").has_value());   // a bare number has no unit
    CHECK(!parseTimeSpan("d").has_value());    // a unit without a number
    CHECK(!parseTimeSpan("5x").has_value());   // unknown unit
    CHECK(!parseTimeSpan("1h1h").has_value()); // a unit twice
    CHECK(!parseTimeSpan("0s").has_value());   // zero is not a span
    CHECK(!parseTimeSpan("-5m").has_value());
    CHECK(!parseTimeSpan("1.5h").has_value());
    CHECK(!parseTimeSpan("1h 30m").has_value());
}

TEST(timeSpanRejectsHugeValuesWithoutOverflowing)
{
    CHECK(!parseTimeSpan("99999999999999999999s").has_value());
    CHECK(!parseTimeSpan("999999999w").has_value());
    CHECK(!parseTimeSpan("4000d").has_value()); // more than ten years
    CHECK(parseTimeSpan("3650d").has_value());
}
