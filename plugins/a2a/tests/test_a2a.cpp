import std;
import nlohmann.json;
import luban.oanet.a2a;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using Json = nlohmann::ordered_json;

namespace {

openanet::Said one(const std::string& message) {
    luban::oanet::A2a it;
    const auto        all = it.read(message);
    return all.size() == 1 ? all.front() : openanet::Said{};
}

}  // namespace

UTest A2a__EachStateHasItsWord{"A2a.EachStateHasItsWord", [] {
    const std::pair<std::string_view, std::string_view> states[] = {{"working", "report"}, {"input-required", "report"}, {"auth-required", "report"}, {"completed", "deliver"}, {"failed", "withdraw"}, {"canceled", "withdraw"}, {"rejected", "decline"}};
    for (const auto& [state, kind] : states) {
        const auto said = one(std::format(R"({{"kind":"task","id":"t1","status":{{"state":"{}","message":{{"parts":[{{"kind":"text","text":"so"}}]}}}}}})", state));
        expect(said.kind == kind && said.matter == "t1" && said.lost.contains("signed nothing")) << state;
        expect(Json::parse(said.body)["said_by"] == "a2a");
    }
    expect(Json::parse(one(R"({"result":{"id":"t","status":{"state":"TASK_STATE_AUTH_REQUIRED"}}})").body)["for"] == "grant") << "the form of 1.0";
    luban::oanet::A2a it;
    for (const auto* nothing : {R"({"id":"t","status":{"state":"submitted"}})", "[]", "", "{}", R"({"method":"message/send","params":{}})", R"({"status":7})"}) expect(it.read(nothing).empty()) << nothing;
}};

UTest A2a__WhatIsWrittenReadsAsItWas{"A2a.WhatIsWrittenReadsAsItWas", [] {
    luban::oanet::A2a it;
    const std::pair<std::string_view, Json> said[] = {{"propose", {{"what", "fix it"}}}, {"say", {{"text", "and this"}}}, {"report", {{"state", "waits"}, {"for", "answer"}, {"text", "which?"}}},
                                                      {"deliver", {{"text", "done"}}}, {"decline", {{"why", "no time"}}}, {"withdraw", {{"why", "too late"}}}};
    for (const auto& [kind, body] : said) {
        const auto back = one(it.write({.kind = std::string{kind}, .body = body.dump(), .matter = "m1", .lost = {}}));
        auto       has  = Json::parse(back.body, nullptr, false);
        has.erase("said_by");
        expect(back.kind == kind && has == body && back.matter == "m1") << kind << back.body;
    }
    expect(it.write({.kind = "close", .body = "{}", .matter = "m", .lost = {}}).empty());
    const auto mixed = one(R"({"id":"t","status":{"state":"completed"},"artifacts":[{"parts":[{"kind":"text","text":"a"},{"kind":"file","file":{}}]}]})");
    expect(Json::parse(mixed.body)["text"] == "a" && mixed.lost.contains("no text")) << "what is lost is said";
}};
