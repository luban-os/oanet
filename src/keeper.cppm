// luban.oanet.keeper: what the subjects of one system agreed on with others and with one another, what they did, and what
// others say of works: kept as the statements themselves, beneath one directory. What it needs of the system it is in is
// one interface, `System`; how a statement gets to somebody, and who may say what, is not known here.
export module luban.oanet.keeper;

import std;
export import luban.oanet.board;
export import luban.oanet.matter;
export import luban.oanet.wipublic;

export namespace luban::oanet {

template <class T>
using Outcome = std::expected<T, std::string>;    // else why not, in a line

class System {
public:
    virtual ~System() = default;
    virtual std::int64_t             now() = 0;    // milliseconds since 1970
    // Signed as a subject of this system; nothing where it is none, or cannot sign now.
    virtual std::optional<Statement> sign(std::string_view subject, Statement what) = 0;
    virtual bool                     is_here(std::string_view subject) = 0;
    // What is known of a subject; nothing: its card is not here.
    virtual std::optional<oself::Known> known(std::string_view subject) = 0;
    // On its way to these; whether and when it comes is not told.
    virtual void                     post(const Statement& what, std::span<const Name> to) = 0;
    // Something new was said to a subject of this system, or in a matter of its.
    virtual void                     came(std::string_view subject, const Statement& what) = 0;
};

struct Bounds {
    std::size_t tasks { 1000 };        // open tasks that are known
    std::size_t deliveries { 100 };    // of subjects that are not known here, to look at
    std::size_t asked { 300 };         // proposals to those here that none of them said a word to
    std::size_t hears { 1000 };        // subjects that want to hear of a class
    std::size_t matter { 1000 };       // statements in one matter; of an open task half of them by whoever does not give it
    std::size_t words { 300 };         // statements to one subject that are of no matter, and how many bytes they are at most
    std::size_t bytes { 1 << 20 };
    std::size_t learnt { std::size_t{64} << 20 };    // bytes of what others did, and of what is said of works
};

// What somebody says; whom it is to, and what it follows, is taken from the matter.
struct Says {
    std::string_view                         kind;
    std::string                              in;        // the matter; empty: it begins one
    std::vector<Name>                        to;        // of one that begins; none: to everybody
    Json                                     body = Json::object();
    std::vector<oself::Part>                 parts;
    std::chrono::milliseconds                good_for { std::chrono::days{14} };
};

// How what came was taken.
enum class Took : std::uint8_t { anew, again, passed };    // `passed`: it is to nobody here, and was passed on

class Keeper {
public:
    Keeper(std::filesystem::path root, System& system, Bounds bounds = {});

    // A subject of this system says something: it is signed, kept and sent. Refused where it would be out of turn.
    Outcome<Statement> say(std::string_view subject, Says what);
    // What came from outside, by the neighbour `from`. Refused where it is not good; that is not told to anybody.
    Outcome<Took>      take(std::string_view text, std::string_view from);

    // The matters of a subject, or of all here: the digest of the `propose`, and with whom.
    struct Line {
        std::string digest;
        Name        with;
        Statement   propose;
        Matter      matter;
    };
    std::vector<Line>      matters(std::string_view subject = {}) const;
    // All that was said in one; empty: there is none.
    std::vector<Statement> said_in(std::string_view digest) const;

    // What was said to a subject, and by it, that began no matter and is not one of its steps: the earliest first. As many as are
    // kept: where there are more, the first of the neighbour that brought most is gone.
    std::vector<Statement> words(std::string_view subject) const;

    // The open tasks that are known, of a class.
    std::vector<Statement> tasks(std::span<const std::string> wanted) const;

    // A subject of this system did something: the next of its record. A private one is told with `tell`.
    Outcome<Statement>     did(std::string_view subject, Json body, bool hidden, std::string_view salt);
    Outcome<std::string>   tell(std::string_view digest) const;
    Outcome<Statement>     attest(std::string_view subject, std::string_view work, std::string_view says, std::optional<openanet::Found> found = {});
    // Works and attestations somebody else has: those that are good are kept.
    std::size_t            learn(const wipublic::Place& place);

    struct Shown {
        Statement          work;
        openanet::Standing standing;
        Json               says;    // its body, or what was told of a private one
    };
    struct Told {
        std::vector<Shown> works;
        bool               all { false }, split { false };    // nothing is missing; two are of one number
    };
    Told                   record_of(std::string_view subject) const;
    // The works and attestations of a subject as they lie beside what it made (openanet 5.8).
    wipublic::Place        place_of(std::string_view subject) const;

    void                   forget_old();

private:
    std::filesystem::path  file(std::string_view part, std::string_view name) const;
    std::vector<Statement> read(std::string_view part, std::string_view name) const;
    Outcome<void>          add(std::string_view part, std::string_view name, const Statement& what);
    Outcome<void>          keep(std::string_view subject, const Statement& what, std::string_view from);
    std::vector<Statement> between(std::span<const Statement> said, std::string_view taker) const;
    Outcome<Took>          take_in_matter(const Statement& s, std::string_view from);
    // What nobody here answered, or nobody here gave, shared by the neighbours it came by. Who brought what is there when it is
    // first asked for is not known: all of that shares what one has.
    struct Held {
        Shares                                         shares;
        std::map<std::string, std::int64_t, std::less<>> until;    // of proposals: when their time is over
    };
    Held&                  asked();
    Outcome<void>          take_proposal(const Statement& s, std::string_view from);
    void                   wants(const Statement& s, std::string_view from);
    void                   pass_on(const Statement& task, std::string_view from);
    void                   forget_most_of_others();
    void                   close_rest(std::string_view subject, const std::string& digest);
    std::string            answers(std::string_view subject) const;

    std::filesystem::path        root_;
    System&                      system_;
    Bounds                       bounds_;
    mutable std::recursive_mutex lock_;
    Board                        board_;
    Shares                       deliveries_;    // of those that are not known here
    oself::Heard                 heard_;
    std::optional<Held>          asked_;         // proposals to those here
    std::map<std::string, Held, std::less<>> of_others_;    // of each open task: what is said in it by whoever does not give it
    struct Wants {
        std::vector<std::vector<std::string>> classes;
        std::int64_t                          when { 0 }, until { 0 };
    };
    std::map<Name, Wants, std::less<>> hears_;    // which classes somebody wants to hear of
    Shares                       wanting_;
};

}  // namespace luban::oanet

module :private;

import mcpplibs.os.fs;

namespace luban::oanet {

namespace {

namespace fs = std::filesystem;
namespace os = mcpplibs::os;

constexpr std::string_view kMatters = "matters", kRecords = "records", kAttests = "attests", kTold = "told", kOffers = "offers", kHears = "hears", kWords = "words";

bool is_of_a_matter(std::string_view kind) {
    using namespace openanet::kind;
    return std::ranges::contains(std::array{accept, decline, report, deliver, close, withdraw}, kind);
}

// A statement that lasts has no end (openself 4.3).
bool lasts(std::string_view kind) {
    using namespace openanet::kind;
    return kind == work || kind == attest || kind == charter;
}

// What can be had from others again: it is there whole or not at all, and nobody waits until it is on the disk.
bool put(const fs::path& at, std::string_view text) {
    std::error_code ignored;
    fs::create_directories(at.parent_path(), ignored);
    const fs::path beside {at.string() + ".new"};
    return os::fs::write(beside, text) && os::fs::rename(beside, at);
}
// What somebody was told that it was taken, or that is one's own word: whoever said it forgets that they have to, and it is here after
// the power was gone.
bool put_to_stay(const fs::path& at, std::string_view text) {
    std::error_code ignored;
    const bool      anew = fs::create_directories(at.parent_path(), ignored);
    return os::fs::write_atomic(at, text) && os::fs::sync(at.parent_path()) && (!anew || os::fs::sync(at.parent_path().parent_path()));
}

constexpr std::int64_t kSeen = std::chrono::milliseconds{std::chrono::days{14}}.count();    // what nobody answered is there for so long after its time
constexpr std::size_t  kLeast = 4096;                                                        // what a file takes, however little is in it

std::unexpected<std::string> no(std::string why) { return std::unexpected(std::move(why)); }

}  // namespace

Keeper::Keeper(fs::path root, System& system, Bounds bounds)
    : root_(std::move(root)), system_(system), bounds_(bounds), board_(bounds.tasks), deliveries_(bounds.deliveries), wanting_(bounds.hears) {
    // The open tasks it knew; who brought them is forgotten, and all of them share what one has.
    for (auto& task : read(kOffers, "known")) static_cast<void>(board_.put(std::move(task), {}, system_.now()));
    std::error_code none;
    for (const auto& one : fs::directory_iterator{root_ / kHears, none} | std::views::transform([](const auto& it) { return it.path().filename().string(); }) | std::ranges::to<std::vector>())
        for (const auto& s : read(kHears, one)) wants(s, {});
}

// Which classes somebody wants to hear of (4.3), for as long as the statement says; what is no class is none.
void Keeper::wants(const Statement& s, std::string_view from) {
    const auto      all    = s.body.value("hears", Json{});
    const auto      forget = [&](const std::string& who) {
        std::error_code none;
        hears_.erase(who);
        wanting_.drop(who);
        fs::remove(file(kHears, who), none);
    };
    if (const auto last = hears_.find(s.from); !all.is_array() || (last != hears_.end() && last->second.when > s.when)) return;
    if (all.empty() || s.until.value_or(0) <= system_.now()) return forget(s.from);
    Wants is {.classes = {}, .when = s.when, .until = *s.until};
    for (const auto& one : all | std::views::take(100))
        if (auto named = class_of({{"class", one}}); !named.empty()) is.classes.push_back(std::move(named));
    if (is.classes.empty()) return;
    const auto gone = wanting_.put(s.from, std::string{from});
    for (const auto& one : gone) forget(one);
    if (std::ranges::contains(gone, s.from)) return;
    hears_[s.from] = std::move(is);
    if (!from.empty()) static_cast<void>(put(file(kHears, s.from), s.text()));
}

fs::path Keeper::file(std::string_view part, std::string_view name) const { return root_ / part / name; }

std::vector<Statement> Keeper::read(std::string_view part, std::string_view name) const {
    const auto text = os::fs::read(file(part, name));
    // One that was being written when the power went is not there: each is written whole.
    return text ? oself::read_all(*text).value_or(std::vector<Statement>{}) : std::vector<Statement>{};
}

Outcome<void> Keeper::add(std::string_view part, std::string_view name, const Statement& what) {
    const auto at   = file(part, name);
    auto       text = os::fs::read(at).value_or(std::string{});
    if (!put_to_stay(at, text += what.text())) return no(std::format("{} cannot be written", at.string()));
    return {};
}

// Beneath each subject one file for each neighbour: whoever brings much has what it brought before go for it.
Outcome<void> Keeper::keep(std::string_view subject, const Statement& what, std::string_view from) {
    const auto part = std::format("{}/{}", kWords, subject);
    if (const auto kept = add(part, openself::is_name(from) ? from : std::string_view{"here"}, what); !kept) return kept;
    struct Brought {
        std::vector<Statement>   all;
        std::vector<std::size_t> sizes;
        std::size_t              gone { 0 }, bytes { 0 };
    };
    std::map<std::string, Brought> each;
    std::size_t                    count = 0, bytes = 0;
    std::error_code                none;
    for (const auto& one : fs::directory_iterator{root_ / part, none}) {
        auto& of = each[one.path().filename().string()];
        of.all   = read(part, one.path().filename().string());
        for (const auto& s : of.all) of.sizes.push_back(s.text().size()), of.bytes += of.sizes.back();
        count += of.all.size(), bytes += of.bytes;
    }
    while (count > bounds_.words || bytes > bounds_.bytes) {
        const auto left = [&](const auto& one) { return bytes > bounds_.bytes ? one.second.bytes : one.second.all.size() - one.second.gone; };
        auto&      most = std::ranges::max_element(each, {}, left)->second;
        const auto size = most.sizes[most.gone++];
        most.bytes -= size, bytes -= size, --count;
    }
    for (const auto& [name, of] : each) {
        if (of.gone == 0) continue;
        std::string text;
        for (const auto& s : of.all | std::views::drop(of.gone)) text += s.text();
        if (const auto wrote = os::fs::write_atomic(file(part, name), text); !wrote) return no(wrote.error().message());
    }
    return {};
}

std::vector<Statement> Keeper::words(std::string_view subject) const {
    const std::scoped_lock held{lock_};
    std::vector<Statement> out;
    if (!openself::is_name(subject)) return out;
    const auto      part = std::format("{}/{}", kWords, subject);
    std::error_code none;
    for (const auto& one : fs::directory_iterator{root_ / part, none}) out.append_range(read(part, one.path().filename().string()));
    std::ranges::sort(out, {}, [](const Statement& s) { return std::pair{s.when, s.digest}; });
    return out;
}

std::string Keeper::answers(std::string_view subject) const {
    const auto known = system_.known(subject);
    return known && !known->card().answers.empty() ? known->card().answers : std::string{subject};
}

// What was said between the giver of an open task and one who takes it: of the giver's, what is to that one.
std::vector<Statement> Keeper::between(std::span<const Statement> said, std::string_view taker) const {
    std::vector<Statement> out;
    for (const auto& s : said)
        if (s.kind == openanet::kind::propose || s.from == taker || std::ranges::contains(s.to, taker)) out.push_back(s);
    return out;
}

std::vector<Statement> Keeper::said_in(std::string_view digest) const {
    const std::scoped_lock held{lock_};
    return openself::is_digest(digest) ? read(kMatters, digest) : std::vector<Statement>{};
}

std::vector<Keeper::Line> Keeper::matters(std::string_view subject) const {
    const std::scoped_lock held{lock_};
    std::vector<Line>      out;
    std::error_code        none;
    for (const auto& one : fs::directory_iterator{root_ / kMatters, none}) {
        const auto said = read(kMatters, one.path().filename().string());
        if (said.empty() || said.front().kind != openanet::kind::propose) continue;
        const auto&       propose = said.front();
        std::set<Name>    takers;
        if (is_open(propose)) {
            for (const auto& s : said)
                if (s.from != propose.from) takers.insert(s.from);
            if (takers.empty()) takers.insert(Name{});
        } else {
            takers.insert(propose.to.front());
        }
        for (const auto& taker : takers) {
            if (!subject.empty() && propose.from != subject && taker != subject) continue;
            out.push_back({.digest = propose.digest, .with = subject == propose.from || subject.empty() ? taker : propose.from, .propose = propose,
                           .matter = matter(is_open(propose) ? between(said, taker) : said, taker, system_.now())});
        }
    }
    std::ranges::sort(out, {}, [](const Line& l) { return std::pair{l.propose.when, l.with}; });
    return out;
}

Outcome<Statement> Keeper::say(std::string_view subject, Says what) {
    const std::scoped_lock held{lock_};
    if (!system_.is_here(subject)) return no("it is no subject of this system");
    const auto now = system_.now();
    Statement  s {.kind = std::string{what.kind}, .from = std::string{subject}, .to = what.to, .in = what.in, .when = now, .body = std::move(what.body), .parts = std::move(what.parts)};
    if (!lasts(s.kind)) s.until = now + std::min(what.good_for, std::chrono::duration_cast<std::chrono::milliseconds>(openself::lasts)).count();
    std::vector<Statement> said;
    if (is_of_a_matter(s.kind)) {
        said = read(kMatters, s.in);
        if (said.empty()) {
            // An open task that somebody here is about to take: it is a matter from now on.
            const auto* task = board_.find(s.in);
            if (!task) return no("there is no such matter");
            said.push_back(*task);
        }
        const auto& propose = said.front();
        const bool  gives   = propose.from == subject;
        const auto  taker   = !is_open(propose) ? propose.to.front() : gives ? (what.to.empty() ? std::string{} : what.to.front()) : std::string{subject};
        if (gives && taker.empty()) return no("it is an open task: say to whom");
        const auto own   = is_open(propose) ? between(said, taker) : said;
        const auto stood = matter(own, taker, now);
        s.to = {gives ? taker : propose.from};
        if (stood.state == openanet::State::disputed && s.kind == openanet::kind::close)
            if (const auto arbiter = oself::text_in(propose.body, "arbiter"); arbiter == subject) s.to = {propose.from, taker};
        s.before = {stood.last};
        auto tried = own;
        tried.push_back(s);
        tried.back().digest = std::string(64, '~');    // after any other of its kind
        if (std::ranges::contains(matter(tried, taker, now).out_of_turn, tried.back().digest)) return no(std::format("the matter is {}: nothing of the kind can be said by it now", openanet::name_of(stood.state)));
    } else if (!s.in.empty()) {
        if (const auto of = read(kMatters, s.in); !of.empty()) s.before = {of.back().digest};
    }
    auto made = system_.sign(subject, std::move(s));
    if (!made) return no("it cannot be signed now");
    if (made->kind == openanet::kind::propose || is_of_a_matter(made->kind)) {
        const auto& matter = made->kind == openanet::kind::propose ? made->digest : made->in;
        if (asked_) asked_->shares.drop(matter), asked_->until.erase(matter);    // it is answered
        if (made->kind != openanet::kind::propose && !os::fs::read(file(kMatters, matter)))
            if (const auto kept = add(kMatters, matter, said.front()); !kept) return std::unexpected(kept.error());
        if (const auto kept = add(kMatters, matter, *made); !kept) return std::unexpected(kept.error());
    } else {
        auto theirs = made->to;
        theirs.push_back(made->from);
        for (const auto& one : theirs)
            if (system_.is_here(one))
                if (const auto kept = keep(one, *made, {}); !kept) return std::unexpected(kept.error());
    }
    if (is_open(*made)) {
        static_cast<void>(board_.put(*made, {}, now));
        pass_on(*made, {});
    }
    std::vector<Name> away;
    for (const auto& to : made->to) {
        if (system_.is_here(to)) system_.came(to, *made);
        else away.push_back(to);
    }
    if (!away.empty()) system_.post(*made, away);
    if (made->kind == openanet::kind::close) {
        deliveries_.drop(std::format("{}/{}", made->in, made->to.front()));    // it was looked at
        close_rest(subject, made->in);
    }
    return std::move(*made);
}

// Of an open task: as many as its giver takes were accepted, and those that delivered beside them are told so.
void Keeper::close_rest(std::string_view subject, const std::string& digest) {
    const auto said = read(kMatters, digest);
    if (said.empty() || !is_open(said.front()) || said.front().from != subject) return;
    std::uint64_t     closed = 0;
    std::vector<Name> rest;
    for (const auto& line : matters(subject)) {
        if (line.digest != digest) continue;
        closed += line.matter.state == openanet::State::closed;
        if (line.matter.state == openanet::State::delivered) rest.push_back(line.with);
    }
    if (closed < accepts(said.front())) return;
    for (const auto& taker : rest) static_cast<void>(say(subject, {.kind = openanet::kind::close, .in = digest, .to = {taker}, .body = {{"outcome", "failed"}, {"why", "taken"}}}));
}

void Keeper::pass_on(const Statement& task, std::string_view from) {
    std::set<Name> to;
    const auto     is = class_of(task.body);
    for (const auto& [who, wants] : hears_)
        if (std::ranges::any_of(wants.classes, [&](const auto& wanted) { return within(is, wanted); })) to.insert(who);
    for (const auto& line : matters())
        if (!line.with.empty() && !system_.is_here(line.with)) to.insert(line.with);
    for (const auto& one : {std::string{from}, task.from}) to.erase(one);
    if (!to.empty()) system_.post(task, std::vector<Name>(to.begin(), to.end()));
}

Outcome<Took> Keeper::take(std::string_view text, std::string_view from) {
    const std::scoped_lock held{lock_};
    const auto now   = system_.now();
    auto       s     = oself::read(text);
    if (!s) return no(std::string{openself::name_of(s.error())});
    const auto known = system_.known(s->from);
    if (!known) return no(std::string{openself::name_of(openself::Fault::author)});
    if (const auto good = known->check(text, now); !good) return no(std::string{openself::name_of(good.error())});
    if (!s->until && !lasts(s->kind)) return no("it does not say until when it is good");
    if (s->until && !heard_.anew(s->digest, *s->until, now)) return Took::again;
    if (is_open(*s)) {
        if (!s->until || !board_.put(*s, std::string{from}, now)) return Took::again;
        pass_on(*s, from);
        return Took::passed;
    }
    if (s->kind == openanet::kind::work || s->kind == openanet::kind::attest) return learn({.works = {*s}, .attests = {*s}}) > 0 ? Outcome<Took>{Took::anew} : Outcome<Took>{Took::again};
    if (std::ranges::none_of(s->to, [&](const Name& to) { return system_.is_here(to); })) return no("it is to nobody here");
    if (s->kind == openanet::kind::propose) {
        if (const auto kept = take_proposal(*s, from); !kept) return std::unexpected(kept.error());
    } else if (is_of_a_matter(s->kind)) {
        if (auto taken = take_in_matter(*s, from); !taken || *taken == Took::again) return taken;
    } else if (const auto hears = s->body.find("hears"); s->kind == openanet::kind::say && hears != s->body.end() && hears->is_array()) {
        wants(*s, from.empty() ? std::string_view{"nobody"} : from);
        return Took::anew;
    } else {
        for (const auto& to : s->to)
            if (system_.is_here(to))
                if (const auto kept = keep(to, *s, from); !kept) return std::unexpected(kept.error());
    }
    for (const auto& to : s->to)
        if (system_.is_here(to)) system_.came(to, *s);
    return Took::anew;
}

Keeper::Held& Keeper::asked() {
    if (asked_) return *asked_;
    asked_.emplace(Shares{bounds_.asked});
    std::error_code none;
    for (const auto& one : fs::directory_iterator{root_ / kMatters, none}) {
        const auto said = read(kMatters, one.path().filename().string());
        if (said.empty() || said.front().kind != openanet::kind::propose || is_open(said.front()) || std::ranges::any_of(said, [&](const Statement& s) { return system_.is_here(s.from); })) continue;
        static_cast<void>(asked_->shares.put(said.front().digest, {}));
        asked_->until.emplace(said.front().digest, said.front().until.value_or(0));
    }
    return *asked_;
}

// Whoever likes may propose something: what nobody here said a word to goes for what comes, that of whoever brought most first.
Outcome<void> Keeper::take_proposal(const Statement& s, std::string_view from) {
    auto&      held = asked();
    const auto gone = held.shares.put(s.digest, std::string{from});
    for (const auto& one : gone) {
        std::error_code none;
        held.until.erase(one);
        if (one != s.digest) fs::remove(file(kMatters, one), none);
    }
    if (std::ranges::contains(gone, s.digest)) return no("there are as many proposals as are looked at");
    held.until.emplace(s.digest, s.until.value_or(0));
    return add(kMatters, s.digest, s);
}

Outcome<Took> Keeper::take_in_matter(const Statement& s, std::string_view from) {
    const auto said = read(kMatters, s.in);
    if (said.empty() || said.front().kind != openanet::kind::propose) return no("it is of no matter here");
    if (std::ranges::contains(said, s.digest, &Statement::digest)) return Took::again;
    if (said.size() >= bounds_.matter) return no("the matter is full");
    const auto& propose = said.front();
    if (is_open(propose) && s.from != propose.from) {
        // Of somebody nobody here has to do with: one delivery at a time, within what all of them share.
        const auto standing = matter(between(said, s.from), s.from, system_.now());
        if (s.kind == openanet::kind::deliver && standing.state == openanet::State::delivered) return no("one delivery of a subject is looked at, at a time");
        if (s.kind == openanet::kind::deliver)
            if (const auto one = std::format("{}/{}", s.in, s.from); std::ranges::contains(deliveries_.put(one, std::string{from}), one)) return no("there are as many deliveries as are looked at");
        // And all that others say in it has half of its room, so that whoever gives it can always say what is to be said.
        const auto [at, first] = of_others_.try_emplace(s.in, Held{Shares{std::max<std::size_t>(1, bounds_.matter / 2)}, {}});
        auto&      held        = at->second;
        if (first) {
            held.until.emplace(s.in, propose.until.value_or(0));
            for (const auto& one : said)
                if (one.from != propose.from) static_cast<void>(held.shares.put(one.digest, {}));
        }
        const auto gone = held.shares.put(s.digest, std::string{from});
        if (std::ranges::contains(gone, s.digest)) return no("there is as much as is kept of what others say in it");
        if (!gone.empty()) {
            std::string text;
            for (const auto& one : said)
                if (!std::ranges::contains(gone, one.digest)) text += one.text();
            if (!put_to_stay(file(kMatters, s.in), text)) return no("it cannot be written");
        }
    } else if (!is_open(propose) && s.from != propose.from && s.from != propose.to.front() && s.from != oself::text_in(propose.body, "arbiter")) {
        return no("whoever says it has no part in the matter");
    }
    if (const auto kept = add(kMatters, s.in, s); !kept) return std::unexpected(kept.error());
    return Took::anew;
}

std::vector<Statement> Keeper::tasks(std::span<const std::string> wanted) const {
    const std::scoped_lock held{lock_};
    std::vector<Statement> out;
    for (const auto* task : board_.of_class(wanted, system_.now())) out.push_back(*task);
    return out;
}

Outcome<Statement> Keeper::did(std::string_view subject, Json body, bool hidden, std::string_view salt) {
    const std::scoped_lock held{lock_};
    if (!system_.is_here(subject)) return no("it is no subject of this system");
    const auto works = read(kRecords, subject);
    const auto have  = wipublic::record(works);
    if (!have.all || have.split) return no("its record is broken here, and nothing is added to it");
    body["n"] = have.works.size() + 1;
    std::string text;
    if (hidden) {
        auto kept = wipublic::keep_private(std::move(body), salt);
        body      = std::move(kept.body);
        text      = std::move(kept.text);
    }
    Statement s {.kind = std::string{openanet::kind::work}, .from = std::string{subject}, .when = system_.now(), .body = std::move(body)};
    if (!have.works.empty()) s.before = {have.works.back()->digest};
    if (!wipublic::reads(s)) return no("it does not say all a work has to (openanet 5.2)");
    if (hidden) {
        std::error_code ignored;
        const auto      at = file(kTold, oself::sha256(text));
        fs::create_directories(at.parent_path(), ignored);
        if (const auto wrote = os::fs::write_atomic(at, text); !wrote) return no(wrote.error().message());
    }
    auto made = system_.sign(subject, std::move(s));
    if (!made) return no("it cannot be signed now");
    if (const auto kept = add(kRecords, subject, *made); !kept) return std::unexpected(kept.error());
    return std::move(*made);
}

Outcome<std::string> Keeper::tell(std::string_view digest) const {
    const std::scoped_lock held{lock_};
    if (openself::is_digest(digest))    // whoever did the work wrote what it is
        if (auto text = os::fs::read(file(kTold, digest))) return std::move(*text);
    return no("nothing is kept of it here");
}

Outcome<Statement> Keeper::attest(std::string_view subject, std::string_view work, std::string_view says, std::optional<openanet::Found> found) {
    const std::scoped_lock held{lock_};
    if (!openself::is_digest(work) || !std::ranges::contains(openanet::says, says) || (says == "redone") != found.has_value()) return no("an attestation says of a work that it was seen, vouched or redone, and of the last what was found");
    Json body {{"work", work}, {"says", says}};
    if (found) body["found"] = openanet::name_of(*found);
    auto made = system_.sign(subject, {.kind = std::string{openanet::kind::attest}, .from = std::string{subject}, .when = system_.now(), .body = std::move(body)});
    if (!made) return no("it cannot be signed now");
    if (const auto kept = add(kAttests, work, *made); !kept) return std::unexpected(kept.error());
    return std::move(*made);
}

std::size_t Keeper::learn(const wipublic::Place& place) {
    const std::scoped_lock held{lock_};
    std::size_t            out = 0;
    std::map<Name, oself::Known, std::less<>> brought;    // by the cards that lie beside the works
    for (const auto& c : place.cards)
        if (auto card = oself::read_card(c, std::min(system_.now(), c.until.value_or(0)))) brought.try_emplace(card->name(), std::move(*card));
    const auto good = [&](const Statement& s) {
        auto known = system_.known(s.from);
        if (const auto one = brought.find(s.from); !known && one != brought.end()) known = one->second;
        return known && known->check(s.text(), system_.now());
    };
    // What is of one file is put there at once: a place holds as many as whoever made it wrote.
    std::map<std::pair<std::string_view, std::string>, std::vector<const Statement*>> each;
    const auto keep = [&](std::string_view part, std::string_view name, const Statement& s) { each[{part, std::string{name}}].push_back(&s); };
    for (const auto& w : place.works)
        // One of this system is kept as it was made here, and by nobody's word.
        if (w.kind == openanet::kind::work && !system_.is_here(w.from) && wipublic::reads(w) && good(w)) keep(kRecords, w.from, w);
    for (const auto& a : place.attests)
        if (const auto of = oself::text_in(a.body, "work"); a.kind == openanet::kind::attest && of && openself::is_digest(*of) && good(a)) keep(kAttests, *of, a);
    for (const auto& [where, these] : each) {
        const auto& [part, name] = where;
        const auto            at = file(part, name);
        std::set<std::string> have;
        for (auto& s : read(part, name)) have.insert(std::move(s.digest));
        std::string text = have.empty() ? std::string{} : os::fs::read(at).value_or(std::string{});
        std::size_t anew = 0;
        for (const auto* s : these) {
            // Anybody may say something of one work: what was said first stays.
            if (part == kAttests && text.size() >= bounds_.bytes) break;
            if (have.insert(s->digest).second) text += s->text(), ++anew;
        }
        // It lies beside the works and can be read there again. Only what was here before is not to be lost by it.
        if (anew != 0 && (have.size() == anew ? put(at, text) : put_to_stay(at, text))) out += anew;
    }
    for (const auto& [digest, text] : place.told)
        if (oself::sha256(text) == digest) static_cast<void>(put(file(kTold, digest), text));
    if (out != 0 || !place.told.empty()) forget_most_of_others();
    return out;
}

// Whoever makes many subjects, each with much that it did, has this system keep no more than its bound: what nobody added to for
// longest goes first. What those here did, and what is said of that, stays.
void Keeper::forget_most_of_others() {
    struct One {
        fs::path           at;
        fs::file_time_type last;
        std::uintmax_t     size;
    };
    std::vector<One> all;
    std::uintmax_t   bytes = 0;
    std::set<std::string, std::less<>> own;    // the works of those here, and what was told of them
    std::error_code  none;
    for (const auto part : {kRecords, kAttests, kTold})
        for (const auto& one : fs::directory_iterator{root_ / part, none}) {
            const auto name = one.path().filename().string();
            if (part == kRecords && system_.is_here(name)) {
                for (auto& w : read(kRecords, name)) own.insert(oself::text_in(w.body, "of").value_or("")), own.insert(std::move(w.digest));
                continue;
            }
            if (own.contains(name)) continue;
            all.push_back({one.path(), one.last_write_time(none), std::max<std::uintmax_t>(one.file_size(none), kLeast)});
            bytes += all.back().size;
        }
    std::ranges::sort(all, {}, &One::last);
    for (const auto& one : all) {
        if (bytes <= bounds_.learnt) return;
        fs::remove(one.at, none);
        bytes -= one.size;
    }
}

Keeper::Told Keeper::record_of(std::string_view subject) const {
    const std::scoped_lock held{lock_};
    Told out;
    if (!openself::is_name(subject)) return out;
    const auto works  = read(kRecords, subject);
    const auto record = wipublic::record(works);
    out.all = record.all, out.split = record.split;
    const auto side = answers(subject);
    // Whose works this side attested: their word for it does not count (5.5).
    std::vector<std::string>           gave;
    std::set<std::string, std::less<>> attested;
    std::error_code                    none;
    for (const auto& one : fs::directory_iterator{root_ / kAttests, none})
        for (const auto& a : read(kAttests, one.path().filename().string()))
            if (answers(a.from) == side && oself::text_in(a.body, "says") != "seen") attested.insert(one.path().filename().string());
    if (!attested.empty())
        for (const auto& other : fs::directory_iterator{root_ / kRecords, none})
            if (const auto name = other.path().filename().string(); name != subject && std::ranges::any_of(read(kRecords, name), [&](const Statement& w) { return attested.contains(w.digest); })) gave.push_back(answers(name));
    for (const auto* w : record.works) {
        Json says = w->body;
        if (const auto text = tell(oself::text_in(w->body, "of").value_or(""))) says = wipublic::told(*w, *text).value_or(says);
        const auto attests = read(kAttests, w->digest);
        out.works.push_back({.work = *w, .standing = wipublic::standing(*w, attests, [&](std::string_view name) { return answers(name); }, gave), .says = std::move(says)});
    }
    return out;
}

wipublic::Place Keeper::place_of(std::string_view subject) const {
    const std::scoped_lock held{lock_};
    wipublic::Place        out;
    if (!openself::is_name(subject)) return out;
    if (const auto known = system_.known(subject)) out.cards.push_back(known->card().statement);
    out.works = read(kRecords, subject);
    for (const auto& w : out.works)
        for (auto& a : read(kAttests, w.digest)) out.attests.push_back(std::move(a));
    return out;
}

void Keeper::forget_old() {
    const std::scoped_lock held{lock_};
    const auto             now = system_.now();
    board_.forget_old(now);
    std::erase_if(of_others_, [&](const auto& one) { return one.second.until.begin()->second + kSeen < now; });
    std::error_code none;
    std::erase_if(asked().until, [&](const auto& one) {
        const bool old = one.second + kSeen < now;
        if (old) asked_->shares.drop(one.first), fs::remove(file(kMatters, one.first), none);
        return old;
    });
    std::erase_if(hears_, [&](const auto& one) {
        const bool old = one.second.until < now;
        if (old) wanting_.drop(one.first), fs::remove(file(kHears, one.first), none);
        return old;
    });
    std::string text;
    for (const auto* task : board_.of_class({}, system_.now())) text += task->text();
    std::error_code ignored;
    fs::create_directories(root_ / kOffers, ignored);
    static_cast<void>(os::fs::write_atomic(file(kOffers, "known"), text));
}

}  // namespace luban::oanet
