#include "logging/name_table.h"
#include "test_framework.h"

using basic_protect::NameEntry;
using basic_protect::NameTable;

TEST(internGivesTheSameIdForTheSameName)
{
    NameTable names;
    const auto stone = names.intern("minecraft:stone");
    CHECK(stone != NameTable::kNone);
    CHECK_EQ(names.intern("minecraft:stone"), stone);
    CHECK(names.intern("minecraft:dirt") != stone);
    CHECK_EQ(names.size(), std::size_t{2});
}

TEST(emptyNameIsNone)
{
    NameTable names;
    CHECK_EQ(names.intern(""), NameTable::kNone);
    CHECK_EQ(names.size(), std::size_t{0});
    CHECK(names.name(NameTable::kNone).empty());
}

TEST(viewsStayValidWhileTheTableGrows)
{
    NameTable names;
    const auto first = names.intern("first");
    const std::string_view view = names.name(first);
    for (int i = 0; i < 5000; ++i) {
        names.intern("name-" + std::to_string(i));
    }
    CHECK_EQ(view, std::string_view("first"));
    CHECK_EQ(names.name(first), std::string_view("first"));
}

TEST(findNeverAddsAName)
{
    NameTable names;
    CHECK(!names.find("Steve").has_value());
    CHECK_EQ(names.size(), std::size_t{0});
}

TEST(findIgnoreCasePrefersExactThenScans)
{
    NameTable names;
    const auto steve = names.intern("Steve");
    CHECK_EQ(names.findIgnoreCase("steve").value_or(0), steve);
    CHECK_EQ(names.findIgnoreCase("STEVE").value_or(0), steve);
    CHECK(!names.findIgnoreCase("Alex").has_value());
}

TEST(unsavedNamesAreSentUntilMarkedSaved)
{
    NameTable names;
    names.intern("a");
    const auto b = names.intern("b");
    CHECK_EQ(names.unsavedNames().size(), std::size_t{2});

    names.markSaved(b);
    CHECK(names.unsavedNames().empty());

    const auto c = names.intern("c");
    const auto unsaved = names.unsavedNames();
    CHECK_EQ(unsaved.size(), std::size_t{1});
    CHECK_EQ(unsaved.front().id, c);
    CHECK_EQ(unsaved.front().name, std::string("c"));
}

TEST(failedFlushLeavesNamesUnsaved)
{
    NameTable names;
    names.intern("a");
    const auto first_try = names.unsavedNames();
    const auto second_try = names.unsavedNames(); // no markSaved in between: the write failed
    CHECK_EQ(first_try.size(), second_try.size());
}

TEST(markSavedIgnoresIdsBeyondTheTable)
{
    NameTable names;
    names.intern("a");
    names.markSaved(9999);
    const auto b = names.intern("b");
    const auto unsaved = names.unsavedNames();
    CHECK_EQ(unsaved.size(), std::size_t{1});
    CHECK_EQ(unsaved.front().id, b);
}

TEST(loadRestoresIdsAndContinuesAfterThem)
{
    NameTable names;
    const std::size_t accepted = names.load({NameEntry{1, "Steve"}, NameEntry{2, "minecraft:stone"}});
    CHECK_EQ(accepted, std::size_t{2});
    CHECK_EQ(names.find("Steve").value_or(0), 1u);
    CHECK_EQ(names.name(2), std::string_view("minecraft:stone"));
    CHECK(names.unsavedNames().empty());
    CHECK_EQ(names.intern("Alex"), 3u);
}

TEST(loadSkipsDamagedEntries)
{
    NameTable names;
    const std::size_t accepted =
        names.load({NameEntry{0, "zero"}, NameEntry{1, "ok"}, NameEntry{1, "same-id"}, NameEntry{2, "ok"},
                    NameEntry{3, ""}, NameEntry{NameTable::kMaxNames + 1, "too-big"}});
    CHECK_EQ(accepted, std::size_t{1});
    CHECK_EQ(names.size(), std::size_t{1});
    CHECK_EQ(names.intern("next"), 2u);
}

TEST(loadWithGapsDoesNotReuseIds)
{
    NameTable names;
    names.load({NameEntry{1, "a"}, NameEntry{5, "e"}});
    CHECK_EQ(names.intern("f"), 6u);
    CHECK(names.name(3).empty());
}
