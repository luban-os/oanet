// Several systems that agree with one another, over a post that loses, repeats and turns round what it carries. Each
// system is one directory and one key for each subject; nothing here knows how a letter gets anywhere.
import std;
import luban.oanet;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
namespace oanet = luban::oanet;
namespace oself = luban::oself;
namespace fs    = std::filesystem;
using oself::Json, oself::Statement, openanet::State;

namespace {

constexpr std::int64_t kHour = 3'600'000;

struct World;

struct Somebody {
    oself::Signer  key;
    oself::KeyLine line;
    oself::Known   known;
};

// A system: its subjects, whom it knows, and what came to it.
struct Here final : oanet::System {
    World&                                     world;
    std::string                                name;
    fs::path                                   root;
    std::map<std::string, Somebody>            subjects;
    std::map<std::string, oself::Known>        knows;
    std::vector<std::pair<std::string, Statement>> heard;
    std::optional<oanet::Keeper>               keeper;

    Here(World& w, std::string n, oanet::Bounds bounds);
    std::string  one(std::string_view called, std::string answers = {});
    std::int64_t now() override;
    std::optional<Statement> sign(std::string_view subject, Statement what) override {
        const auto at = subjects.find(std::string{subject});
        return at == subjects.end() ? std::nullopt : oself::signed_by(std::move(what), at->second.key);
    }
    bool is_here(std::string_view subject) override { return subjects.contains(std::string{subject}); }
    std::optional<oself::Known> known(std::string_view subject) override {
        if (const auto at = subjects.find(std::string{subject}); at != subjects.end()) return at->second.known;
        const auto at = knows.find(std::string{subject});
        return at == knows.end() ? std::nullopt : std::optional{at->second};
    }
    void post(const Statement& what, std::span<const std::string> to) override;
    void came(std::string_view subject, const Statement& what) override { heard.emplace_back(subject, what); }
    void knows_of(const Here& other) { for (const auto& [n, s] : other.subjects) knows.insert_or_assign(n, s.known); }

    oanet::Matter with(std::string_view digest, std::string_view whom = {}) const {
        for (const auto& line : keeper->matters())
            if (line.digest == digest && (whom.empty() || line.matter.taker == whom)) return line.matter;
        return {.state = State::unknown};
    }
};

struct Letter { std::string text, from, to; };

struct World {
    fs::path                         root { fs::temp_directory_path() / std::format("oanet-{:x}", std::random_device{}()) };
    std::int64_t                     time { 1'800'000'000'000 };
    std::deque<Letter>               on_the_way;
    std::vector<std::unique_ptr<Here>> systems;
    unsigned char                    keys { 0 };

    ~World() { std::error_code ec; fs::remove_all(root, ec); }
    Here& system(std::string name, oanet::Bounds bounds = {}) { return *systems.emplace_back(std::make_unique<Here>(*this, std::move(name), bounds)); }
    Here* of(std::string_view subject) {
        for (auto& s : systems)
            if (s->subjects.contains(std::string{subject})) return s.get();
        return nullptr;
    }
    // All that is on the way arrives, and what that sets out.
    int  arrive() {
        int n = 0;
        for (; !on_the_way.empty(); ++n) {
            const auto letter = std::move(on_the_way.front());
            on_the_way.pop_front();
            if (auto* there = of(letter.to)) static_cast<void>(there->keeper->take(letter.text, letter.from));
        }
        return n;
    }
};

Here::Here(World& w, std::string n, oanet::Bounds bounds) : world(w), name(std::move(n)), root(w.root / name) { keeper.emplace(root, *this, bounds); }
std::int64_t Here::now() { return ++world.time; }
void Here::post(const Statement& what, std::span<const std::string> to) {
    for (const auto& one : to) world.on_the_way.push_back({what.text(), subjects.begin()->first, one});
}

oself::Signer key_of(std::uint32_t n) {
    oself::Bytes32 seed {};
    for (int i = 0; i < 4; ++i) seed[static_cast<std::size_t>(i)] = static_cast<unsigned char>(n >> (8 * i));
    return oself::signer(seed);
}

Somebody somebody(std::uint32_t n, std::int64_t now, std::string_view called, std::string answers) {
    auto key  = key_of(2 * n);
    auto line = oself::begin(openself::Subject::agent, key, key_of(2 * n + 1).key, now).value();
    auto card = oself::write_card(line, {.n = 1, .called = std::string{called}, .answers = std::move(answers)}, now, std::chrono::days{30}, key).value();
    return {key, line, oself::Known{oself::read_card(card, now).value()}};
}

std::string Here::one(std::string_view called, std::string answers) {
    auto s = somebody(++world.keys, world.time, called, std::move(answers));
    auto n = s.line.name();
    subjects.emplace(n, std::move(s));
    return n;
}

const std::string kResult(64, 'e');

std::string digest_of(const oanet::Outcome<Statement>& said) { return said ? said->digest : std::string{}; }
std::string_view why(const auto& outcome) { return outcome ? std::string_view{"done"} : std::string_view{outcome.error()}; }

}  // namespace

UTest Keeper__TwoSystemsHaveTheSameOfAMatter{"Keeper.TwoSystemsHaveTheSameOfAMatter", clause{"OANET-MATTER"}, [] {
    World world;
    auto &a = world.system("a"), &b = world.system("b");
    const auto giver = a.one("giver"), taker = b.one("taker");
    a.knows_of(b), b.knows_of(a);
    const auto asked = a.keeper->say(giver, {.kind = "propose", .to = {taker}, .body = {{"what", "fix the reader"}}});
    expect(fatal(asked.has_value())) << why(asked);
    const auto matter = asked->digest;
    world.arrive();
    expect(eq(b.heard.size(), 1u) && b.with(matter).state == State::proposed);
    expect(!a.keeper->say(giver, {.kind = "accept", .in = matter})) << "the giver does not take it";
    expect(!b.keeper->say(taker, {.kind = "close", .in = matter, .body = {{"outcome", "accepted"}}})) << "the taker does not close it";
    for (const auto& [who, kind, body] : std::vector<std::tuple<Here*, std::string_view, Json>>{
             {&b, "accept", Json::object()}, {&b, "report", {{"state", "waits"}, {"for", "answer"}}}, {&b, "report", {{"state", "working"}}}}) {
        const auto said = who->keeper->say(who == &a ? giver : taker, {.kind = kind, .in = matter, .body = body});
        expect(said.has_value()) << kind << why(said);
        world.arrive();
        expect(a.with(matter).state == b.with(matter).state && a.with(matter).waits_for == b.with(matter).waits_for);
    }
    expect(b.keeper->say(taker, {.kind = "deliver", .in = matter, .parts = {{"branch", 10, kResult}}}).has_value());
    world.arrive();
    expect(a.with(matter).state == State::delivered && a.with(matter).delivered.front().digest == kResult);
    expect(!a.keeper->say(giver, {.kind = "close", .in = matter, .to = {"x"}, .body = {{"outcome", "odd"}}})) << "that is no outcome";
    expect(a.keeper->say(giver, {.kind = "close", .in = matter, .body = {{"outcome", "accepted"}}}).has_value());
    world.arrive();
    expect(a.with(matter).state == State::closed && b.with(matter).state == State::closed);
    expect(!b.keeper->say(taker, {.kind = "withdraw", .in = matter})) << "it is over";
    // Another of the same directory has it as it was.
    oanet::Keeper again{a.root, a};
    expect(eq(again.matters(giver).size(), 1u) && again.matters(giver).front().matter.state == State::closed && again.matters(giver).front().with == taker);
}};

// One system is a whole network: two of its agents agree as they would with others, and nothing is posted.
UTest Keeper__OneSystemIsANetwork{"Keeper.OneSystemIsANetwork", clause{"OANET-ALONE"}, [] {
    World world;
    auto& a = world.system("a");
    const auto one = a.one("one"), other = a.one("other");
    const auto matter = digest_of(a.keeper->say(one, {.kind = "propose", .to = {other}, .body = {{"what", "look at it"}}}));
    expect(a.keeper->say(other, {.kind = "deliver", .in = matter}).has_value() && a.keeper->say(one, {.kind = "close", .in = matter, .body = {{"outcome", "accepted"}}}).has_value());
    expect(a.with(matter).state == State::closed && world.on_the_way.empty() && eq(a.heard.size(), 3u));
    expect(a.keeper->did(other, {{"what", matter}, {"outcome", "completed"}, {"result", kResult}, {"criterion", nullptr}, {"environment", nullptr}}, false, "").has_value());
    expect(eq(a.keeper->record_of(other).works.size(), 1u)) << "what it did here is in its record before it knows anybody";
}};

// A word that is of no matter is there for whoever it was to when they look, however long that takes; and nobody who says
// much keeps the words of others out.
UTest Keeper__WhatWasSaidIsThereForWhoeverItWasTo{"Keeper.WhatWasSaidIsThereForWhoeverItWasTo", clause{"OANET-WORDS"}, [] {
    World world;
    auto &a = world.system("a"), &loud = world.system("loud"), &b = world.system("b", {.words = 12, .bytes = 6000});
    const auto one = a.one("one"), noisy = loud.one("noisy"), other = b.one("other"), third = b.one("third");
    b.knows_of(a), b.knows_of(loud), a.knows_of(b), loud.knows_of(b);
    const auto says = [](const Statement& s) { return oself::text_in(s.body, "text").value_or(""); };
    expect(a.keeper->say(one, {.kind = "say", .to = {other}, .body = {{"text", "are you there"}}}).has_value());
    world.arrive();
    const auto had = b.keeper->words(other);
    expect(fatal(eq(had.size(), 1u) && eq(says(had.front()), "are you there") && had.front().from == one));
    expect(eq(a.keeper->words(one).size(), 1u) && b.keeper->words(third).empty() && b.keeper->matters().empty()) << "by whoever said it as well, and by nobody else";
    expect(oanet::Keeper(b.root, b).words(other).size() == 1u) << "another program finds it";
    // Two of one system: each has it, and it went nowhere.
    expect(b.keeper->say(third, {.kind = "say", .in = had.front().digest, .to = {other}, .body = {{"text", "it is for you"}}}).has_value());
    expect(eq(b.keeper->words(other).size(), 2u) && eq(b.keeper->words(third).size(), 1u) && world.on_the_way.empty());
    // By number, and by size: what goes is of whoever brought most.
    for (int i = 0; i < 40; ++i) static_cast<void>(loud.keeper->say(noisy, {.kind = "say", .to = {other}, .body = {{"text", std::to_string(i)}}}));
    world.arrive();
    auto left = b.keeper->words(other);
    expect(eq(left.size(), 12u) && eq(says(left.front()), "are you there") && eq(says(left[1]), "it is for you") && eq(says(left.back()), "39"));
    for (int i = 0; i < 4; ++i) static_cast<void>(loud.keeper->say(noisy, {.kind = "say", .to = {other}, .body = {{"text", std::string(3000, 'x')}}}));
    world.arrive();
    left = b.keeper->words(other);
    std::size_t bytes = 0;
    for (const auto& s : left) bytes += s.text().size();
    expect(le(bytes, 6000u) && eq(says(left.front()), "are you there") && eq(says(left[1]), "it is for you") && eq(says(left.back()).size(), 3000u)) << bytes;
}};

UTest Keeper__WhatIsLostRepeatedOrTurnedRoundIsNoOtherMatter{"Keeper.WhatIsLostRepeatedOrTurnedRoundIsNoOtherMatter", clause{"OANET-MATTER"}, [] {
    World world;
    auto &a = world.system("a"), &b = world.system("b");
    const auto giver = a.one("giver"), taker = b.one("taker"), other = b.one("other");
    a.knows_of(b), b.knows_of(a);
    const auto matter = digest_of(a.keeper->say(giver, {.kind = "propose", .to = {taker}, .body = {{"what", "it"}}}));
    world.arrive();
    static_cast<void>(b.keeper->say(taker, {.kind = "accept", .in = matter}));
    static_cast<void>(b.keeper->say(taker, {.kind = "deliver", .in = matter, .parts = {{"branch", 10, kResult}}}));
    // The delivery comes first, and twice; then what it follows.
    expect(fatal(eq(world.on_the_way.size(), 2u)));
    const auto accept = world.on_the_way[0], deliver = world.on_the_way[1];
    world.on_the_way.clear();
    expect(a.keeper->take(deliver.text, taker) == oanet::Took::anew && a.keeper->take(deliver.text, taker) == oanet::Took::again);
    expect(eq(a.with(matter).missing.size(), 1u)) << "that something is missing is told";
    expect(a.keeper->take(accept.text, taker) == oanet::Took::anew);
    expect(a.with(matter).missing.empty() && a.with(matter).state == State::delivered);
    // Changed on the way, of somebody without a part in it, of nobody known, to nobody here.
    auto changed = deliver.text;
    changed[changed.find("\"when\"") + 8] ^= 1;
    expect(!a.keeper->take(changed, taker));
    const auto foreign = b.sign(other, {.kind = "withdraw", .from = other, .to = {giver}, .in = matter, .before = {matter}, .when = world.time, .until = world.time + kHour});
    expect(!a.keeper->take(foreign->text(), other));
    const auto stranger = somebody(999, world.time, "stranger", {});
    const auto unknown  = oself::signed_by({.kind = "say", .from = stranger.line.name(), .to = {giver}, .when = world.time, .until = world.time + kHour}, stranger.key);
    expect(eq(why(a.keeper->take(unknown->text(), other)), "author")) << "nobody here knows them: that is what is said";
    const auto misled = b.sign(taker, {.kind = "say", .from = taker, .to = {other}, .when = world.time, .until = world.time + kHour});
    expect(!a.keeper->take(misled->text(), taker));
    expect(a.with(matter).state == State::delivered && a.with(matter).out_of_turn.empty());
}};

UTest Keeper__AnOpenTaskIsPassedOnAndTheFirstThatHoldIsTaken{"Keeper.AnOpenTaskIsPassedOnAndTheFirstThatHoldIsTaken", clause{"OANET-TASKS"}, [] {
    World world;
    auto &a = world.system("a"), &b = world.system("b"), &c = world.system("c");
    const auto giver = a.one("giver"), between = b.one("between"), first = c.one("first"), second = c.one("second");
    // a and c do not know one another: b does both. That c wants to hear of such work it told b.
    a.knows_of(b), b.knows_of(a), b.knows_of(c), c.knows_of(b);
    c.knows_of(a), a.knows_of(c);    // by the cards that lie beside the work
    expect(b.keeper->take(c.sign(first, {.kind = "say", .from = first, .to = {between}, .when = world.time, .until = world.time + kHour, .body = {{"hears", Json::array({Json::array({"code", "c++"})})}}})->text(), first) == oanet::Took::anew);
    expect(a.keeper->take(b.sign(between, {.kind = "say", .from = between, .to = {giver}, .when = world.time, .until = world.time + kHour, .body = {{"hears", Json::array({Json::array({"code"})})}}})->text(), between) == oanet::Took::anew);
    const auto other = digest_of(a.keeper->say(giver, {.kind = "propose", .body = {{"what", "write a song"}, {"class", {"music"}}}}));
    const auto task  = digest_of(a.keeper->say(giver, {.kind = "propose", .body = {{"what", "fix it"}, {"class", {"code", "c++", "fix"}}}}));
    world.arrive();
    const std::vector<std::string> code {"code"};
    expect(eq(b.keeper->tasks({}).size(), 1u) && eq(c.keeper->tasks(code).size(), 1u)) << "whoever wants to hear of it does, and of nothing else";
    expect(c.keeper->tasks({}).front().digest == task && c.keeper->tasks({}).front().from == giver) << "it stays its giver's";
    expect(!c.keeper->say(first, {.kind = "deliver", .in = other})) << "nobody here knows of that one";
    for (const auto& who : {first, second}) expect(c.keeper->say(who, {.kind = "deliver", .in = task, .parts = {{"branch", 10, kResult}}}).has_value());
    world.arrive();
    expect(a.with(task, first).state == State::delivered && a.with(task, second).state == State::delivered);
    expect(!a.keeper->say(giver, {.kind = "close", .in = task, .body = {{"outcome", "accepted"}}})) << "with whom has to be said";
    expect(a.keeper->say(giver, {.kind = "close", .in = task, .to = {first}, .body = {{"outcome", "accepted"}}}).has_value());
    world.arrive();
    expect(c.with(task, first).state == State::closed && c.with(task, second).state == State::failed && c.with(task, second).why == "taken") << "and whoever came later is told";
}};

// Ten thousand subjects that came through one neighbour have that neighbour's share, of tasks and of deliveries.
UTest Board__AThousandSubjectsOfOneNeighbourHaveItsShare{"Board.AThousandSubjectsOfOneNeighbourHaveItsShare", clause{"OANET-SHARES"}, [] {
    oanet::Shares shares{100};
    for (int i = 0; i < 10; ++i) expect(shares.put(std::format("honest {}", i), "neighbour").empty());
    for (int i = 0; i < 10'000; ++i) static_cast<void>(shares.put(std::format("made {}", i), "the one that brought them"));
    expect(eq(shares.size(), 100u) && eq(shares.size_of("neighbour"), 10u) && eq(shares.size_of("the one that brought them"), 90u));
    for (int i = 10; i < 60; ++i) static_cast<void>(shares.put(std::format("honest {}", i), "neighbour"));
    expect(eq(shares.size(), 100u) && eq(shares.size_of("neighbour"), 50u)) << "and whoever has less takes back an equal share";
    shares.drop("honest 3");
    expect(eq(shares.size(), 99u) && !shares.holds("honest 3") && shares.holds("honest 4"));

    World world;
    auto& a = world.system("a", {.tasks = 50});
    const auto giver = a.one("giver");
    const auto own   = digest_of(a.keeper->say(giver, {.kind = "propose", .body = {{"what", "own"}}}));
    for (std::uint32_t i = 0; i < 500; ++i) {
        const auto made = somebody(1000 + i, world.time, "made", {});
        a.knows.emplace(made.line.name(), made.known);
        static_cast<void>(a.keeper->take(oself::signed_by({.kind = "propose", .from = made.line.name(), .when = world.time, .until = world.time + kHour, .body = {{"what", "spam"}}}, made.key)->text(), "one neighbour"));
    }
    const auto known = a.keeper->tasks({});
    expect(eq(known.size(), 50u) && std::ranges::contains(known, own, &Statement::digest));
}};

// Whoever writes to a system fills what there is for those it came by, and keeps nobody else from being heard: not whoever gives a
// task, not the others who take it, not those who ask for something.
UTest Keeper__WhoeverSaysMuchFillsTheirOwnShare{"Keeper.WhoeverSaysMuchFillsTheirOwnShare", clause{"OANET-SHARES"}, clause{"OANET-BOUND"}, [] {
    World world;
    auto &a = world.system("a", {.asked = 10, .hears = 10, .matter = 40}), &b = world.system("b");
    const auto giver = a.one("giver"), loud = b.one("loud"), other = b.one("other"), third = b.one("third");
    a.knows_of(b), b.knows_of(a);
    const auto says = [&](const std::string& from, Statement s, std::string_view by) {
        s.from = from, s.when = world.time++;
        if (!s.until) s.until = world.time + kHour;
        const auto made = b.sign(from, std::move(s)).value();
        return std::pair{made.digest, a.keeper->take(made.text(), by)};
    };
    const auto task = digest_of(a.keeper->say(giver, {.kind = "propose", .body = {{"what", "fix it"}}}));
    expect(says(other, {.kind = "accept", .to = {giver}, .in = task}, "a quiet one").second.has_value());
    for (int i = 0; i < 200; ++i) static_cast<void>(says(loud, {.kind = "report", .to = {giver}, .in = task, .body = {{"state", "working"}, {"n", i}}}, "a loud one"));
    expect(a.keeper->said_in(task).size() <= 21) << a.keeper->said_in(task).size();
    expect(says(other, {.kind = "deliver", .to = {giver}, .in = task, .parts = {{"branch", 10, kResult}}}, "a quiet one").second.has_value()) << "there is room for another";
    expect(a.with(task, other).state == State::delivered && a.keeper->say(giver, {.kind = "close", .in = task, .to = {other}, .body = {{"outcome", "accepted"}}}).has_value());

    // What nobody answered goes for what comes; what somebody here said a word to stays, and so does what those here ask of others.
    const auto own   = digest_of(a.keeper->say(giver, {.kind = "propose", .to = {third}, .body = {{"what", "own"}}}));
    const auto first = says(other, {.kind = "propose", .to = {giver}, .body = {{"what", "please"}}}, "a loud one").first;
    expect(a.keeper->say(giver, {.kind = "accept", .in = first}).has_value());
    const auto quiet = says(third, {.kind = "propose", .to = {giver}, .body = {{"what", "please too"}}}, "a quiet one").first;
    for (int i = 0; i < 50; ++i) static_cast<void>(says(loud, {.kind = "propose", .to = {giver}, .body = {{"what", i}}}, "a loud one"));
    const auto matters = [&] { return std::set<std::string>{std::from_range, a.keeper->matters() | std::views::transform(&oanet::Keeper::Line::digest)}; };
    expect(eq(matters().size(), 13u)) << "the task, two that go on, and ten that nobody answered";
    for (const auto& one : {task, own, first, quiet}) expect(matters().contains(one));
    // One that starts again has the same bound, and what is long over goes.
    a.keeper.emplace(a.root, a, oanet::Bounds{.asked = 10, .hears = 10, .matter = 40});
    static_cast<void>(says(loud, {.kind = "propose", .to = {giver}, .body = {{"what", "one more"}}}, "a loud one"));
    expect(eq(matters().size(), 13u));
    world.time += 15 * 24 * kHour;
    a.keeper->forget_old();
    expect(matters() == std::set{task, own, first});

    // Who wants to hear of a class does as long as they said; a thousand who do share one bound, and what is no class is none.
    const auto wants = [&](const std::string& who, Json classes, std::string_view by) { static_cast<void>(says(who, {.kind = "say", .to = {giver}, .body = {{"hears", std::move(classes)}}}, by)); };
    const auto told  = [&](Json classes) {
        world.on_the_way.clear();
        static_cast<void>(a.keeper->say(giver, {.kind = "propose", .body = {{"what", world.time}, {"class", std::move(classes)}}}));
        return std::set<std::string>{std::from_range, world.on_the_way | std::views::transform(&Letter::to)};
    };
    expect(told({"music"}).contains(other)) << "one with whom there is a matter";
    static_cast<void>(says(other, {.kind = "withdraw", .to = {giver}, .in = first}, "a quiet one"));
    wants(loud, Json::array({"music", 7, Json::array(), Json::object()}), "a loud one");
    wants(third, Json::array({Json::array({"code"})}), "a quiet one");
    for (std::uint32_t i = 0; i < 50; ++i) {
        const auto made = somebody(5000 + i, world.time, "made", {});
        a.knows.emplace(made.line.name(), made.known);
        static_cast<void>(a.keeper->take(oself::signed_by({.kind = "say", .from = made.line.name(), .to = {giver}, .when = world.time, .until = world.time + kHour, .body = {{"hears", Json::array({Json::array({"code"})})}}}, made.key)->text(), "a loud one"));
    }
    std::error_code none;
    expect(eq(std::ranges::distance(fs::directory_iterator{a.root / "hears", none}), 10));
    expect(told({"code"}).contains(third) && !fs::exists(a.root / "hears" / loud));
    world.time += 2 * kHour;
    a.keeper->forget_old();
    expect(std::ranges::distance(fs::directory_iterator{a.root / "hears", none}) == 0) << "what they said is over";
}};

UTest Record__APrivateWorkIsToldLaterAndNotBefore{"Record.APrivateWorkIsToldLaterAndNotBefore", clause{"OANET-RECORD"}, [] {
    World world;
    auto &a = world.system("a"), &b = world.system("b");
    const auto doer = a.one("doer"), other = b.one("other");
    const Json body {{"what", "an engine"}, {"outcome", "completed"}, {"result", kResult}, {"criterion", nullptr}, {"environment", nullptr}};
    expect(!a.keeper->did(doer, {{"what", "nothing said of how it went"}}, false, ""));
    const auto open = a.keeper->did(doer, body, false, ""), hidden = a.keeper->did(doer, body, true, std::string(32, '7'));
    expect(fatal(open.has_value() && hidden.has_value())) << why(open) << why(hidden);
    expect(!hidden->text().contains("engine") && !hidden->text().contains(kResult));
    // What lies beside the work is enough: b never met them.
    auto place = oanet::wipublic::read_place(oanet::wipublic::written(a.keeper->place_of(doer)));
    expect(place.refused.empty() && eq(place.works.size(), 2u) && place.told.empty());
    expect(eq(b.keeper->learn(place), 2u) && eq(b.keeper->learn(place), 0u));
    auto told = b.keeper->record_of(doer);
    expect(told.all && !told.split && told.works[1].standing == openanet::Standing::hidden && !told.works[1].says.contains("result"));
    place.told.emplace(*oself::text_in(hidden->body, "of"), a.keeper->tell(*oself::text_in(hidden->body, "of")).value());
    static_cast<void>(b.keeper->learn(place));
    told = b.keeper->record_of(doer);
    expect(eq(told.works[1].says.value("what", std::string{}), "an engine")) << "it is what was named then";
    auto other_text = place.told.begin()->second;
    other_text.replace(other_text.find("engine"), 6, "rocket");
    expect(!oanet::wipublic::told(*hidden, other_text));
    // One that is left out is seen to be missing.
    auto less = place;
    less.works.erase(less.works.begin());
    auto& c = world.system("c");
    static_cast<void>(c.keeper->learn(less));
    expect(!c.keeper->record_of(doer).all);
    static_cast<void>(other);
}};

// Giver and doer sign for each other; whoever is about to rely on it does it again, and all have it from them.
UTest Record__WhatTwoSignForEachOtherIsOverturnedByWhoeverLooks{"Record.WhatTwoSignForEachOtherIsOverturnedByWhoeverLooks", clause{"OANET-RECORD"}, [] {
    World world;
    auto &a = world.system("a"), &b = world.system("b");
    const auto one = a.one("one"), friend_ = a.one("friend");
    const Json body {{"what", "all tests pass"}, {"outcome", "completed"}, {"result", kResult}, {"criterion", {{"digest", std::string(64, 'c')}, {"with", nullptr}}}, {"environment", nullptr}};
    const auto work = digest_of(a.keeper->did(one, body, false, "")), its = digest_of(a.keeper->did(friend_, body, false, ""));
    expect(a.keeper->attest(friend_, work, "redone", openanet::Found::pass).has_value() && a.keeper->attest(one, its, "redone", openanet::Found::pass).has_value());
    expect(a.keeper->record_of(one).works.front().standing == openanet::Standing::stated) << "their word for one another does not count";
    std::vector<std::string> lookers;
    for (const auto* n : {"x", "y", "z"}) lookers.push_back(b.one(n));
    b.knows_of(a);
    static_cast<void>(b.keeper->learn(a.keeper->place_of(one)));
    const auto stands = [&] { return b.keeper->record_of(one).works.front().standing; };
    expect(b.keeper->attest(lookers[0], work, "redone", openanet::Found::fail).has_value() && stands() == openanet::Standing::in_conflict);
    expect(b.keeper->attest(lookers[1], work, "redone", openanet::Found::fail).has_value() && b.keeper->attest(lookers[2], work, "redone", openanet::Found::fail).has_value());
    expect(stands() == openanet::Standing::overturned);
    expect(!b.keeper->attest(lookers[0], work, "redone")) << "what was found has to be said";
    a.knows_of(b);
    expect(eq(a.keeper->learn(b.keeper->place_of(one)), 3u) && a.keeper->record_of(one).works.front().standing == openanet::Standing::overturned) << "and their own system has it too";
}};

// A place is written by whoever likes: as much as it holds is read in its own time, and no more is kept than there is room for.
UTest Record__WhatAPlaceHoldsHasABound{"Record.WhatAPlaceHoldsHasABound", clause{"OANET-RECORD"}, clause{"OANET-BOUND"}, [] {
    World world;
    auto &a = world.system("a"), &b = world.system("b", {.learnt = 200'000});
    const auto ada = a.one("ada"), bea = a.one("bea"), own = b.one("own");
    const Json body {{"what", "x"}, {"outcome", "completed"}, {"result", kResult}, {"criterion", nullptr}, {"environment", nullptr}};
    const auto mine = digest_of(b.keeper->did(own, body, false, ""));
    b.knows_of(a);
    oanet::wipublic::Place large, small;
    std::vector<std::string> before;
    for (int n = 1; n <= 3000; ++n) {
        auto work = body;
        work["n"] = n;
        auto made = a.sign(ada, {.kind = "work", .from = ada, .when = a.now(), .before = before, .body = work}).value();
        before = {made.digest};
        large.attests.push_back(a.sign(ada, {.kind = "attest", .from = ada, .when = a.now(), .body = {{"work", made.digest}, {"says", "redone"}, {"found", "pass"}}}).value());
        large.works.push_back(std::move(made));
    }
    const auto began = std::chrono::steady_clock::now();
    expect(eq(b.keeper->learn(large), 6000u) && eq(b.keeper->learn(large), 6000u)) << "more than there is room for: nothing of it stayed";
    expect(b.keeper->record_of(ada).works.empty());
    auto& c = world.system("c");
    c.knows_of(a);
    expect(eq(c.keeper->learn(large), 6000u) && eq(c.keeper->learn(large), 0u) && eq(c.keeper->record_of(ada).works.size(), 3000u) && c.keeper->record_of(ada).all);
    expect(std::chrono::steady_clock::now() - began < std::chrono::seconds{60});
    // What a private work names is a digest, or nothing is looked for.
    expect(!b.keeper->tell("/dev/zero") && !b.keeper->tell("../matters"));
    // What is of this system stays, with what is said of it; and there is room for others again.
    small.works = {digest_of(a.keeper->did(bea, body, false, "")).empty() ? Statement{} : a.keeper->place_of(bea).works.front()};
    small.attests = {a.sign(ada, {.kind = "attest", .from = ada, .when = a.now(), .body = {{"work", mine}, {"says", "seen"}}}).value()};
    expect(eq(b.keeper->learn(small), 2u) && eq(b.keeper->record_of(bea).works.size(), 1u) && eq(b.keeper->place_of(own).attests.size(), 1u) && eq(b.keeper->record_of(own).works.size(), 1u));
}};

UTest Groups__ADecisionFollowsFromItsVotes{"Groups.ADecisionFollowsFromItsVotes", clause{"OANET-GROUPS"}, [] {
    World world;
    auto& a = world.system("a");
    const auto x = a.one("x"), y = a.one("y"), z = a.one("z");
    const auto charter = a.sign(x, {.kind = "charter", .from = x, .when = world.time, .body = {{"called", "circle"}, {"members", {x, y, z}}, {"joins", "asked"}, {"moves", "members"}, {"passes", "majority"}, {"answers", x}}}).value();
    expect(oanet::groups::reads(charter));
    std::vector<Statement> votes;
    for (const auto& [who, body] : std::vector<std::pair<std::string, Json>>{{x, {{"for", "yes"}}}, {y, {{"for", "no"}, {"why", "too early"}}}, {z, {{"for", "yes"}}}})
        votes.push_back(a.sign(who, {.kind = "vote", .from = who, .when = a.now(), .until = world.time + kHour, .body = body}).value());
    const auto itself = [](std::string_view name) { return std::string{name}; };
    const auto tally  = oanet::groups::tally(charter, votes, itself);
    expect(tally.passed && eq(tally.dissent.size(), 1u) && tally.dissent.front() == votes[1].digest) << "who said no, and why, goes with it";
    auto decide = a.sign(x, {.kind = "decide", .from = x, .when = world.time, .body = oanet::groups::decision(tally)}).value();
    expect(oanet::groups::follows(decide, tally));
    decide.body["passed"] = false;
    expect(!oanet::groups::follows(decide, tally));
    expect(!oanet::groups::tally(charter, votes, [](std::string_view) { return "one person"; }).dissent.empty() || oanet::groups::tally(charter, votes, [](std::string_view) { return "one person"; }).counted.size() == 1u) << "copies of one have one vote";
}};
