import std;
import luban.oanet.files;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using openanet::Finding;

UTest Files__AResultHoldsWhatIsSaidOrItIsToldWhatNot{"Files.AResultHoldsWhatIsSaidOrItIsToldWhatNot", [] {
    luban::oanet::Files it;
    for (const bool holds : {true, false}) {
        const auto sample = it.sample(holds);
        expect(it.judge(sample.result, sample.conditions).found == (holds ? Finding::pass : Finding::fail));
    }
    const std::string text = "one\ntwo\n";
    const openanet::Result result {.files = {{.name = "src/a", .bytes = {text.begin(), text.end()}}}};
    const auto found = [&](std::string_view conditions) { return it.judge(result, std::string{conditions}).found; };
    expect(found(R"({"files":{"src/a":{"has":["two"],"has-not":["three"]}}})") == Finding::pass);
    expect(found(R"({"files":{"src/a":{"has-not":["two"]}}})") == Finding::fail && found(R"({"files":{"src/b":{}}})") == Finding::fail);
    expect(found(R"({"files":{"src/a":{"digest":"0000"}}})") == Finding::fail);
    for (const auto* odd : {"", "[]", "{}", R"({"files":{}})", R"({"files":{"src/a":{"compiles":true}}})"}) expect(found(odd) == Finding::unclear) << odd << ": what it does not know is not passed over";
}};
