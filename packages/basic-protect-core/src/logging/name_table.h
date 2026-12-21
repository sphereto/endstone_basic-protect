/// @file name_table.h
/// Maps names (players, block types, entity types, block states) to small stable ids and back, so records carry
/// integers instead of strings. Used on the main thread only; the database copy is written from snapshots.

#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace basic_protect {

struct NameEntry {
    std::uint32_t id = 0;
    std::string name;
};

class NameTable {
public:
    /// The id meaning "no name". Real ids start at 1.
    static constexpr std::uint32_t kNone = 0;
    /// A guard against a damaged database or a runaway source: no more than this many names are kept.
    static constexpr std::uint32_t kMaxNames = 16'000'000;

    NameTable() = default;
    // The lookup map points into this object's own storage, so a copy would point into the original.
    NameTable(const NameTable &) = delete;
    NameTable &operator=(const NameTable &) = delete;

    /// Returns the id of a name, adding it when it is new. An empty name gives kNone. When the table is full a new
    /// name also gives kNone (existing names still work).
    std::uint32_t intern(std::string_view name);

    /// Exact lookup. Never adds a name, so it is safe for input typed by players.
    [[nodiscard]] std::optional<std::uint32_t> find(std::string_view name) const;

    /// Exact lookup first, then a case-insensitive scan. For player names typed in commands.
    [[nodiscard]] std::optional<std::uint32_t> findIgnoreCase(std::string_view name) const;

    /// The name for an id, or an empty view for kNone or an unknown id. The view stays valid for the table's life.
    [[nodiscard]] std::string_view name(std::uint32_t id) const;

    /// Loads names read from the database at startup. Skips entries with id 0, an id above kMaxNames, a duplicate id
    /// or a duplicate name. Returns how many were accepted. Everything loaded counts as already saved.
    std::size_t load(const std::vector<NameEntry> &entries);

    /// Names added since the last markSaved, to be written to the database.
    [[nodiscard]] std::vector<NameEntry> unsavedNames() const;

    /// Call after the entries returned by unsavedNames (up to and including `up_to_id`) reached the database. If the
    /// write failed, do not call it: the next flush simply sends them again.
    void markSaved(std::uint32_t up_to_id);

    [[nodiscard]] std::size_t size() const;

private:
    std::deque<std::string> storage_; // a deque never moves its elements, so views into it stay valid
    std::unordered_map<std::string_view, std::uint32_t> ids_;
    std::vector<std::string_view> by_id_{std::string_view{}}; // slot 0 is kNone
    std::uint32_t saved_up_to_ = 0;
};

} // namespace basic_protect
