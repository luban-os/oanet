// luban.oanet.wipublic: work in public (openanet 5): a record of what a subject did, what others found who did it again, and
// who is to do so. It uses nothing else of openanet: a person or a package has it alone.
export module luban.oanet.wipublic;

import std;
export import luban.oself;
export import openanet;

export namespace luban::oanet::wipublic {

using oself::Json;
using oself::Statement;

// Who answers for a subject; whoever is not known to have one answers itself.
using Answers = std::function<std::string(std::string_view name)>;

struct Record {
    std::vector<const Statement*> works;            // those that follow one another from the first
    bool                          all { false };    // and there are no others
    bool                          split { false };  // two are of one number
};
// `works`: of one subject, in any order, each good.
Record record(std::span<const Statement> works);

// What a work is, where it says all it has to (5.2); nothing else.
bool reads(const Statement& work);
// How it stands by what others found (5.5). `gave`: who answers for those of whose works the doer's side attested one.
openanet::Standing standing(const Statement& work, std::span<const Statement> attests, const Answers& answers, std::span<const std::string> gave);

// The body of a private work, and the text that is told of it later, with its salt (5.6).
struct Kept {
    Json        body;
    std::string text;
};
Kept keep_private(Json body, std::string_view salt);
// What a private work says, where the text is the one it named.
std::optional<Json> told(const Statement& work, std::string_view text);

// Who does a work again (5.7); empty: nobody.
std::string draw(std::string_view nonce, std::string_view result, std::span<const std::string> from, std::uint64_t one_in);
// The digest a giver names before it gives the nonce.
inline std::string promised(std::string_view nonce) { return oself::sha256(nonce); }

// What lies in the directory of a place that holds works (5.8), read whole.
struct Place {
    std::vector<Statement>                          cards, works, attests, tasks;
    std::map<std::string, std::string, std::less<>> told;        // by their digests
    std::vector<std::string>                        refused;     // of what does not read: the file, and why
};
using Files = std::map<std::string, std::string, std::less<>>;    // by their names beneath `wipublic/`
Place read_place(const Files& files);
Files written(const Place& place);

}  // namespace luban::oanet::wipublic

module :private;

namespace luban::oanet::wipublic {

namespace {

std::uint64_t number_of(const Statement& work) { return static_cast<std::uint64_t>(oself::number_in(work.body, "n").value_or(0)); }

bool digest_or_null(const Json& body, const char* name) {
    const auto it = body.find(name);
    return it != body.end() && (it->is_null() || (it->is_string() && openself::is_digest(it->get_ref<const std::string&>())));
}

std::uint64_t leading(std::string_view hex) {
    std::uint64_t out = 0;
    std::from_chars(hex.data(), hex.data() + 16, out, 16);
    return out;
}

}  // namespace

bool reads(const Statement& w) {
    if (w.kind != openanet::kind::work || w.until || number_of(w) == 0 || w.before.size() != (number_of(w) == 1 ? 0u : 1u)) return false;
    const auto hidden = w.body.find("private");
    if (hidden != w.body.end() && hidden->is_boolean() && hidden->get<bool>()) return openself::is_digest(oself::text_in(w.body, "of").value_or(""));
    const auto outcome   = oself::text_in(w.body, "outcome").value_or("");
    const auto criterion = w.body.find("criterion");
    return oself::text_in(w.body, "what") && std::ranges::contains(openanet::outcomes, outcome) && digest_or_null(w.body, "environment") && criterion != w.body.end() &&
           (criterion->is_null() || (criterion->is_object() && openself::is_digest(oself::text_in(*criterion, "digest").value_or("")))) &&
           (outcome != "completed" || openself::is_digest(oself::text_in(w.body, "result").value_or("")));
}

Record record(std::span<const Statement> works) {
    Record                                   out;
    std::map<std::uint64_t, const Statement*> by;
    for (const auto& w : works)
        if (const auto [at, anew] = by.emplace(number_of(w), &w); !anew && at->second->digest != w.digest) out.split = true;
    if (out.split) return out;
    for (std::uint64_t n = 1; by.contains(n); ++n) {
        const auto* w = by[n];
        if (n == 1 ? !w->before.empty() : w->before != std::vector{out.works.back()->digest}) break;
        out.works.push_back(w);
    }
    out.all = out.works.size() == by.size();
    return out;
}

openanet::Standing standing(const Statement& work, std::span<const Statement> attests, const Answers& answers, std::span<const std::string> gave) {
    using openanet::Standing;
    if (const auto hidden = work.body.find("private"); hidden != work.body.end() && hidden->is_boolean() && hidden->get<bool>()) return Standing::hidden;
    std::vector<const Statement*> redone;
    for (const auto& a : attests)
        if (oself::text_in(a.body, "work") == work.digest && oself::text_in(a.body, "says") == "redone") redone.push_back(&a);
    std::ranges::sort(redone, {}, [](const Statement* a) { return std::pair{a->when, std::string_view{a->digest}}; });
    const auto                               doer = answers(work.from);
    std::map<std::string, std::string, std::less<>> last;    // what each who answers found last
    for (const auto* a : redone)
        if (const auto by = answers(a->from); by != doer && !std::ranges::contains(gave, by)) last[by] = oself::text_in(a->body, "found").value_or("");
    const auto count = [&](std::string_view word) { return std::ranges::count(last | std::views::values, word); };
    const auto pass = count("pass"), fail = count("fail");
    if (fail >= 3 && fail > pass) return Standing::overturned;
    return fail > 0 ? Standing::in_conflict : pass > 0 ? Standing::held : Standing::stated;
}

Kept keep_private(Json body, std::string_view salt) {
    body["salt"] = salt;
    const auto n = body["n"];
    auto       text = body.dump(-1, ' ', false, Json::error_handler_t::replace);
    return {.body = {{"n", n}, {"private", true}, {"of", oself::sha256(text)}}, .text = std::move(text)};
}

std::optional<Json> told(const Statement& work, std::string_view text) {
    if (oself::text_in(work.body, "of") != oself::sha256(text)) return std::nullopt;
    auto json = oself::read_object(text);
    return json.is_object() && json.contains("n") && json["n"] == work.body["n"] ? std::optional{std::move(json)} : std::nullopt;
}

std::string draw(std::string_view nonce, std::string_view result, std::span<const std::string> from, std::uint64_t one_in) {
    const auto h = oself::sha256(std::format("{}{}", nonce, result));
    if (from.empty() || one_in == 0 || leading(h) % one_in != 0) return {};
    return from[leading(std::string_view{h}.substr(16)) % from.size()];
}

Place read_place(const Files& files) {
    Place out;
    const std::pair<std::string_view, std::vector<Statement>*> kinds[] = {{openanet::place::cards, &out.cards}, {openanet::place::works, &out.works}, {openanet::place::attests, &out.attests}, {openanet::place::tasks, &out.tasks}};
    for (const auto& [name, text] : files) {
        const auto one = std::ranges::find(kinds, name, &std::pair<std::string_view, std::vector<Statement>*>::first);
        if (one != std::end(kinds)) {
            if (auto all = oself::read_all(text)) *one->second = std::move(*all);
            else out.refused.push_back(std::format("{}: {}", name, openself::name_of(all.error())));
        } else if (name.starts_with("told/")) {
            const auto digest = name.substr(5);
            if (oself::sha256(text) == digest) out.told.emplace(digest, text);
            else out.refused.push_back(std::format("{}: another text", name));
        }
    }
    return out;
}

Files written(const Place& place) {
    Files      out;
    const auto put = [&](std::string_view name, const std::vector<Statement>& all) {
        std::string text;
        for (const auto& s : all) text += s.text();
        if (!text.empty()) out.emplace(name, std::move(text));
    };
    put(openanet::place::cards, place.cards);
    put(openanet::place::works, place.works);
    put(openanet::place::attests, place.attests);
    put(openanet::place::tasks, place.tasks);
    for (const auto& [digest, text] : place.told) out.emplace(std::format("{}/{}", openanet::place::told, digest), text);
    return out;
}

}  // namespace luban::oanet::wipublic
