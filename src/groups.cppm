// luban.oanet.groups: a decision of several (openanet 6): what follows from a charter and the votes on a motion.
export module luban.oanet.groups;

import std;
export import luban.oself;
export import openanet;

export namespace luban::oanet::groups {

using oself::Json;
using oself::Statement;

struct Tally {
    bool                     passed { false };
    std::size_t              yes { 0 }, no { 0 }, abstain { 0 };
    std::vector<std::string> counted, dissent;    // digests of the votes; of those that said no and why
};

// Whether it says all a charter has to (6.1).
bool  reads(const Statement& charter);
// The votes of members, one for each who answers, the last. That each is good, and came before the end of the motion, is
// whoever's who gathered them.
Tally tally(const Statement& charter, std::span<const Statement> votes, const std::function<std::string(std::string_view)>& answers);
// The body of the decision that follows (6.2), and whether one that somebody else made does.
Json  decision(const Tally& tally);
bool  follows(const Statement& decide, const Tally& tally);

}  // namespace luban::oanet::groups

module :private;

namespace luban::oanet::groups {

namespace {

constexpr std::string_view kPasses[] = {"majority", "two-thirds", "all"};

}  // namespace

bool reads(const Statement& c) {
    const auto members = c.body.find("members"), moves = c.body.find("moves");
    return c.kind == openanet::kind::charter && !c.until && members != c.body.end() && members->is_array() && !members->empty() && moves != c.body.end() &&
           std::ranges::contains(kPasses, oself::text_in(c.body, "passes").value_or("")) && openself::is_name(oself::text_in(c.body, "answers").value_or(""));
}

Tally tally(const Statement& charter, std::span<const Statement> votes, const std::function<std::string(std::string_view)>& answers) {
    std::vector<const Statement*> all;
    const auto                    members = charter.body.find("members");
    const auto is_member = [&](const std::string& name) { return members != charter.body.end() && members->is_array() && std::ranges::contains(*members, Json(name)); };
    const auto word      = [](const Statement& v) { return oself::text_in(v.body, "for").value_or(""); };
    for (const auto& v : votes)
        if (v.kind == openanet::kind::vote && is_member(v.from) && (word(v) == "yes" || word(v) == "no" || word(v) == "abstain")) all.push_back(&v);
    std::ranges::sort(all, {}, [](const Statement* v) { return std::pair{v->when, std::string_view{v->digest}}; });
    std::map<std::string, const Statement*> last;
    for (const auto* v : all) last[answers(v->from)] = v;
    Tally out;
    for (const auto* v : last | std::views::values) {
        out.counted.push_back(v->digest);
        ++(word(*v) == "yes" ? out.yes : word(*v) == "no" ? out.no : out.abstain);
        if (word(*v) == "no" && oself::text_in(v->body, "why")) out.dissent.push_back(v->digest);
    }
    std::ranges::sort(out.counted);
    std::ranges::sort(out.dissent);
    const auto passes = oself::text_in(charter.body, "passes").value_or("");
    const bool enough = passes == "majority" ? out.yes > out.no : passes == "two-thirds" ? out.yes > 0 && 3 * out.yes >= 2 * (out.yes + out.no) : passes == "all" && out.yes > 0 && out.no == 0;
    out.passed        = enough && std::cmp_greater_equal(out.counted.size(), oself::number_in(charter.body, "quorum").value_or(1));
    return out;
}

Json decision(const Tally& t) { return {{"passed", t.passed}, {"votes", t.counted}, {"dissent", t.dissent}}; }

bool follows(const Statement& decide, const Tally& t) { return decide.kind == openanet::kind::decide && decide.body == decision(t); }

}  // namespace luban::oanet::groups
