// luban.oanet.board: what came from subjects that are not known here, open tasks and deliveries, held within one bound that
// all of them share (openanet 4.4), as `Shares` of oself has it.
export module luban.oanet.board;

import std;
export import luban.oself;
export import openanet;

export namespace luban::oanet {

using oself::Shares;

// The open tasks a system knows of.
class Board {
public:
    explicit Board(std::size_t most) : shares_(most) {}

    // A good open task, and which neighbour brought it (its own: empty). Whether it is anew: only then it is passed on.
    bool                                put(oself::Statement task, std::string from, std::int64_t now);
    std::vector<const oself::Statement*> of_class(std::span<const std::string> wanted, std::int64_t now) const;
    const oself::Statement*             find(std::string_view digest) const;
    void                                forget_old(std::int64_t now);
    std::size_t                         size() const { return tasks_.size(); }

private:
    Shares                                               shares_;
    std::map<std::string, oself::Statement, std::less<>> tasks_;
    oself::Heard                                         heard_;    // one that was dropped is not taken for a new one
};

// A class (3.6) as an array of words; empty where it has none.
std::vector<std::string> class_of(const oself::Json& body);
// Whether a task of `is` is one somebody who wants `wanted` hears of: it begins with all of its words.
bool                     within(std::span<const std::string> is, std::span<const std::string> wanted);

}  // namespace luban::oanet

module :private;

namespace luban::oanet {

bool Board::put(oself::Statement task, std::string from, std::int64_t now) {
    if (task.kind != openanet::kind::propose || !task.to.empty() || !task.until || *task.until <= now || !heard_.anew(task.digest, *task.until, now)) return false;
    const auto digest = task.digest;
    tasks_.emplace(digest, std::move(task));
    const auto gone = shares_.put(digest, std::move(from));
    for (const auto& one : gone) tasks_.erase(one);
    return !std::ranges::contains(gone, digest);
}

std::vector<const oself::Statement*> Board::of_class(std::span<const std::string> wanted, std::int64_t now) const {
    std::vector<const oself::Statement*> out;
    for (const auto& task : tasks_ | std::views::values)
        if (*task.until > now && within(class_of(task.body), wanted)) out.push_back(&task);
    std::ranges::sort(out, {}, [](const oself::Statement* t) { return *t->until; });
    return out;
}

const oself::Statement* Board::find(std::string_view digest) const {
    const auto at = tasks_.find(digest);
    return at == tasks_.end() ? nullptr : &at->second;
}

void Board::forget_old(std::int64_t now) {
    std::erase_if(tasks_, [&](const auto& one) {
        const bool old = *one.second.until <= now;
        if (old) shares_.drop(one.first);
        return old;
    });
}

std::vector<std::string> class_of(const oself::Json& body) {
    std::vector<std::string> out;
    if (const auto it = body.find("class"); it != body.end() && it->is_array())
        for (const auto& word : *it)
            if (word.is_string()) out.push_back(word.get<std::string>());
    return out;
}

bool within(std::span<const std::string> is, std::span<const std::string> wanted) { return is.size() >= wanted.size() && std::ranges::equal(is.first(wanted.size()), wanted); }

}  // namespace luban::oanet
