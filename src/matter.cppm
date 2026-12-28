// luban.oanet.matter: a commitment as its statements make it (openanet 3): what follows from them and the time, and from
// nothing else, so that both sides that have the same statements have the same.
export module luban.oanet.matter;

import std;
export import luban.oself;
export import openanet;

export namespace luban::oanet {

using oself::Json;
using oself::Statement;
using Name = std::string;    // of a subject (openself 2.3)

struct Matter {
    openanet::State          state { openanet::State::proposed };
    Name                     giver, taker;          // the taker is empty while nobody took an open one
    std::vector<std::string> out_of_turn;           // digests of what nobody could say then
    std::vector<std::string> missing;               // digests that `before` names and that are not there
    std::string              last;                  // the digest of what was said last, by which the next is bound
    std::string              waits_for;             // of one that waits: `answer`, `grant`, or another word
    std::vector<oself::Part> delivered;             // what was delivered last
    std::string              why;                   // of what ended it, or disputes it
};

// `said`: the `propose` and what was said in it, in any order, each good. `taker`: of an open task, with whom.
Matter matter(std::span<const Statement> said, std::string_view taker, std::int64_t now);

// The statements in the order they are taken (3.4): by `before`, then by kind, then by digest. `missing` gets what is not
// there.
std::vector<const Statement*> in_order(std::span<const Statement> said, std::vector<std::string>& missing);

// Whether an open task (4.1): it is to nobody.
inline bool is_open(const Statement& propose) { return propose.kind == openanet::kind::propose && propose.to.empty(); }
// How many deliveries its giver takes (4.2).
std::uint64_t accepts(const Statement& propose);

}  // namespace luban::oanet

module :private;

namespace luban::oanet {

namespace {

using openanet::State;

constexpr std::string_view kOrder[] = {openanet::kind::accept, openanet::kind::decline, openanet::kind::report, openanet::kind::deliver, openanet::kind::close, openanet::kind::withdraw};

// The state after a statement, by who says it in which state (3.3); nothing: it is out of turn.
std::optional<State> after(const Matter& m, const Statement& s, std::string_view arbiter) {
    const bool takes = s.from == m.taker, gives = s.from == m.giver;
    const auto any   = [&](auto... states) { return ((m.state == states) || ...); };
    const auto word  = [&](const char* name) { return oself::text_in(s.body, name).value_or(""); };
    if (s.kind == openanet::kind::accept && takes && any(State::proposed)) return State::working;
    if (s.kind == openanet::kind::decline && takes && any(State::proposed)) return State::declined;
    if (s.kind == openanet::kind::deliver && takes && any(State::proposed, State::working, State::waiting, State::disputed)) return State::delivered;
    if (s.kind == openanet::kind::withdraw && (takes || gives) && !openanet::over(m.state)) return State::withdrawn;
    if (s.kind == openanet::kind::report && takes && any(State::working, State::waiting)) {
        const auto state = word("state");
        if (state == "working") return State::working;
        if (state == "waits") return State::waiting;
    }
    if (s.kind == openanet::kind::close) {
        const auto outcome  = word("outcome");
        const bool by_giver = gives && any(State::delivered), by_arbiter = !arbiter.empty() && s.from == arbiter && any(State::disputed);
        if ((by_giver || by_arbiter) && outcome == "accepted") return State::closed;
        if ((by_giver || by_arbiter) && outcome == "failed") return State::failed;
        if (by_giver && outcome == "disputed") return State::disputed;
    }
    return std::nullopt;
}

}  // namespace

std::uint64_t accepts(const Statement& propose) {
    const auto n = oself::number_in(propose.body, "accepts");
    return n && *n > 0 ? static_cast<std::uint64_t>(*n) : 1;
}

std::vector<const Statement*> in_order(std::span<const Statement> said, std::vector<std::string>& missing) {
    std::map<std::string_view, const Statement*> by;
    for (const auto& s : said) by.emplace(s.digest, &s);
    std::map<std::string_view, std::size_t>                    waits;    // for how many others
    std::map<std::string_view, std::vector<const Statement*>> then;
    const auto rank = [](const Statement* s) { return std::pair{std::ranges::find(kOrder, s->kind) == std::end(kOrder) ? -1 : std::ranges::find(kOrder, s->kind) - std::begin(kOrder), std::string_view{s->digest}}; };
    const auto later = [&](const Statement* a, const Statement* b) { return rank(a) > rank(b); };
    std::priority_queue<const Statement*, std::vector<const Statement*>, decltype(later)> ready{later};
    for (const auto& [digest, s] : by) {
        std::set<std::string_view> names;
        for (const auto& b : s->before)
            if (by.contains(b)) names.insert(b);
            else if (s->kind != openanet::kind::propose && !std::ranges::contains(missing, b)) missing.push_back(b);
        for (const auto b : names) then[b].push_back(s);
        if (names.empty()) ready.push(s);
        else waits[digest] = names.size();
    }
    std::vector<const Statement*> out;
    while (!ready.empty()) {
        const auto* s = ready.top();
        ready.pop();
        out.push_back(s);
        for (const auto* next : then[s->digest])
            if (--waits[next->digest] == 0) ready.push(next);
    }
    return out;
}

Matter matter(std::span<const Statement> said, std::string_view taker, std::int64_t now) {
    Matter     out;
    const auto first = std::ranges::find(said, openanet::kind::propose, &Statement::kind);
    if (first == said.end()) return out;
    out.giver = first->from;
    out.taker = first->to.empty() ? std::string{taker} : first->to.front();
    out.last  = first->digest;
    const auto arbiter = oself::text_in(first->body, "arbiter").value_or("");
    for (const auto* s : in_order(said, out.missing)) {
        if (s->digest == first->digest) continue;
        const auto next = s->in == first->digest && s->kind != openanet::kind::propose ? after(out, *s, arbiter) : std::nullopt;
        if (!next) {
            out.out_of_turn.push_back(s->digest);
            continue;
        }
        out.state     = *next;
        out.last      = s->digest;
        out.waits_for = *next == State::waiting ? oself::text_in(s->body, "for").value_or("") : "";
        if (s->kind == openanet::kind::deliver) out.delivered = s->parts;
        if (openanet::over(*next) || *next == State::disputed) out.why = oself::text_in(s->body, "why").value_or("");
    }
    if (first->until && now > *first->until && (out.state == State::proposed || out.state == State::working || out.state == State::waiting)) out.state = State::unknown;
    return out;
}

}  // namespace luban::oanet
