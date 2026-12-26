// oanet against openanet: its vectors, by the functions everything else here uses.
import std;
import luban.oanet;
import openanet.conformance;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
namespace oanet = luban::oanet;
namespace oself = luban::oself;
using openanet::conformance::Lines;

namespace {

// The vectors hold first lines; that a statement is good is openself's.
oself::Statement unsigned_one(std::string_view line) { return oself::read(std::format("{}\n{}\n", line, std::string(128, '0'))).value(); }
std::vector<oself::Statement> all_of(Lines lines) { return lines | std::views::transform(unsigned_one) | std::ranges::to<std::vector>(); }
std::vector<std::string> names_of(Lines names) { return names | std::views::transform([](auto n) { return std::string{n}; }) | std::ranges::to<std::vector>(); }
auto by(const openanet::conformance::Answers& answers) {
    return [&](std::string_view name) { const auto it = answers.find(name); return it == answers.end() ? std::string{name} : it->second; };
}

class Oanet final : public openanet::conformance::Implementation {
public:
    bool has(openanet::Part) const override { return true; }
    openanet::conformance::Matter matter(Lines lines, std::string_view taker, std::int64_t now) override {
        const auto m = oanet::matter(all_of(lines), taker, now);
        return {m.state, m.out_of_turn.size(), m.missing.size()};
    }
    openanet::conformance::Record record(Lines works) override {
        const auto all = all_of(works);
        const auto r   = oanet::wipublic::record(all);
        return {r.works.size(), r.all, r.split};
    }
    openanet::Standing standing(std::string_view work, Lines attests, const openanet::conformance::Answers& answers, Lines gave) override {
        return oanet::wipublic::standing(unsigned_one(work), all_of(attests), by(answers), names_of(gave));
    }
    std::string draw(std::string_view nonce, std::string_view result, Lines from, std::uint64_t one_in) override { return oanet::wipublic::draw(nonce, result, names_of(from), one_in); }
    openanet::conformance::Votes votes(std::string_view charter, Lines votes, const openanet::conformance::Answers& answers) override {
        const auto t = oanet::groups::tally(unsigned_one(charter), all_of(votes), by(answers));
        return {t.passed, t.yes, t.no, t.abstain};
    }
};

}  // namespace

UTest Openanet__TheVectorsHold{"Openanet.TheVectorsHold", clause{"OANET-CONFORMANCE"}, [] {
    Oanet      it;
    const auto report = openanet::conformance::check(it);
    expect(report.ok()) << (report.failed | std::views::take(10) | std::views::join_with('\n') | std::ranges::to<std::string>());
    expect(gt(report.held, 330) && eq(report.left_out, 0));
}};
