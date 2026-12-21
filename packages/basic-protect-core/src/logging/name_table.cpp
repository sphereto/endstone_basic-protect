#include "logging/name_table.h"

#include "logging/ascii_lowercase.h"

#include <algorithm>

namespace basic_protect {

std::uint32_t NameTable::intern(std::string_view name)
{
    if (name.empty()) {
        return kNone;
    }
    if (const auto known = find(name)) {
        return *known;
    }
    if (by_id_.size() > kMaxNames) {
        return kNone;
    }
    const std::string_view stored = storage_.emplace_back(name);
    const auto id = static_cast<std::uint32_t>(by_id_.size());
    by_id_.push_back(stored);
    ids_.emplace(stored, id);
    return id;
}

std::optional<std::uint32_t> NameTable::find(std::string_view name) const
{
    const auto found = ids_.find(name);
    if (found == ids_.end()) {
        return std::nullopt;
    }
    return found->second;
}

std::optional<std::uint32_t> NameTable::findIgnoreCase(std::string_view name) const
{
    if (const auto exact = find(name)) {
        return exact;
    }
    const std::string wanted = asciiLowercase(name);
    for (std::size_t id = 1; id < by_id_.size(); ++id) {
        if (!by_id_[id].empty() && asciiLowercase(by_id_[id]) == wanted) {
            return static_cast<std::uint32_t>(id);
        }
    }
    return std::nullopt;
}

std::string_view NameTable::name(std::uint32_t id) const
{
    if (id == kNone || id >= by_id_.size()) {
        return {};
    }
    return by_id_[id];
}

std::size_t NameTable::load(const std::vector<NameEntry> &entries)
{
    std::size_t accepted = 0;
    for (const NameEntry &entry : entries) {
        if (entry.id == kNone || entry.id > kMaxNames || entry.name.empty()) {
            continue;
        }
        if (entry.id < by_id_.size() && !by_id_[entry.id].empty()) {
            continue; // duplicate id
        }
        if (ids_.contains(entry.name)) {
            continue; // duplicate name
        }
        if (entry.id >= by_id_.size()) {
            by_id_.resize(static_cast<std::size_t>(entry.id) + 1);
        }
        const std::string_view stored = storage_.emplace_back(entry.name);
        by_id_[entry.id] = stored;
        ids_.emplace(stored, entry.id);
        ++accepted;
    }
    saved_up_to_ = static_cast<std::uint32_t>(by_id_.size() - 1);
    return accepted;
}

std::vector<NameEntry> NameTable::unsavedNames() const
{
    std::vector<NameEntry> unsaved;
    for (std::size_t id = static_cast<std::size_t>(saved_up_to_) + 1; id < by_id_.size(); ++id) {
        if (!by_id_[id].empty()) {
            unsaved.push_back(NameEntry{static_cast<std::uint32_t>(id), std::string(by_id_[id])});
        }
    }
    return unsaved;
}

void NameTable::markSaved(std::uint32_t up_to_id)
{
    const auto last = static_cast<std::uint32_t>(by_id_.size() - 1);
    saved_up_to_ = std::max(saved_up_to_, std::min(up_to_id, last));
}

std::size_t NameTable::size() const
{
    return ids_.size();
}

} // namespace basic_protect
