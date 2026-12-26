// luban.oanet.a2a: messages of A2A as what openanet says, and the other way (openanet 7.2). It reads the form of 0.3 and
// that of 1.0, whose states are written `TASK_STATE_WORKING`, and writes that of 0.3.
export module luban.oanet.a2a;

import std;
export import openlifa.openanet.conversion;

export namespace luban::oanet {

class A2a final : public openanet::Conversion {
public:
    std::string                 protocol() const override { return "a2a 0.3"; }
    std::vector<openanet::Said> read(const std::string& message) override;
    std::string                 write(const openanet::Said& said) override;
};

}  // namespace luban::oanet

module :private;

import nlohmann.json;

namespace luban::oanet {

namespace {

using Json = nlohmann::ordered_json;

constexpr std::string_view kUnsigned = "the other side signed nothing";

std::string text_in(const Json& of, const char* name) {
    const auto it = of.is_object() ? of.find(name) : of.end();
    return it != of.end() && it->is_string() ? it->get<std::string>() : std::string{};
}
Json object_in(const Json& of, const char* name) {
    const auto it = of.is_object() ? of.find(name) : of.end();
    return it != of.end() && it->is_object() ? *it : Json::object();
}

// The words of a message or an artifact; what it has besides them is told as lost.
std::string words_of(const Json& of, bool& more) {
    std::string out;
    const auto  parts = of.is_object() ? of.find("parts") : of.end();
    if (parts == of.end() || !parts->is_array()) return out;
    for (const auto& part : *parts) {
        const auto text = text_in(part, "text");
        if (text.empty()) more = true;
        else out += (out.empty() ? "" : "\n") + text;
    }
    return out;
}

std::string state_of(std::string word) {
    if (word.starts_with("TASK_STATE_")) word.erase(0, 11);
    std::ranges::transform(word, word.begin(), [](char c) { return c == '_' ? '-' : c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    return word == "cancelled" ? "canceled" : word;
}

Json message(std::string_view role, const std::string& text, const std::string& matter) {
    return {{"kind", "message"}, {"role", role}, {"messageId", std::format("{}-{}", matter, role)}, {"taskId", matter}, {"parts", Json::array({{{"kind", "text"}, {"text", text}}})}};
}

Json task(const std::string& matter, std::string_view state, const std::string& text) {
    Json status {{"state", state}};
    if (!text.empty()) status["message"] = message("agent", text, matter);
    return {{"kind", "task"}, {"id", matter}, {"contextId", matter}, {"status", std::move(status)}};
}

}  // namespace

std::vector<openanet::Said> A2a::read(const std::string& text) {
    auto json = Json::parse(text, nullptr, false);
    // A request to begin or to go on; an answer or an update with what it is about in it; or that by itself.
    const auto method = text_in(json, "method");
    if (json.is_object() && json.contains("result")) json = object_in(json, "result");
    if (json.is_object() && json.contains("task")) json = object_in(json, "task");
    if (json.is_object() && json.contains("statusUpdate")) json = object_in(json, "statusUpdate");
    bool more = false;
    const auto said = [&](std::string_view kind, Json body, std::string matter) {
        body["said_by"] = "a2a";
        return std::vector<openanet::Said>{{.kind = std::string{kind}, .body = body.dump(), .matter = std::move(matter), .lost = more ? std::format("{}; a part that is no text", kUnsigned) : std::string{kUnsigned}}};
    };
    if (method == "message/send" || method == "message/stream" || method == "SendMessage" || method == "SendStreamingMessage") {
        const auto one   = object_in(object_in(json, "params"), "message");
        const auto words = words_of(one, more);
        const auto goes_on = text_in(one, "taskId");
        if (words.empty() && !more) return {};
        return goes_on.empty() ? said("propose", {{"what", words}}, text_in(one, "messageId")) : said("say", {{"text", words}}, goes_on);
    }
    if (method == "tasks/cancel" || method == "CancelTask") return said("withdraw", Json::object(), text_in(object_in(json, "params"), "id"));
    const auto status = object_in(json, "status");
    const auto state  = state_of(text_in(status, "state"));
    const auto matter = text_in(json, json.is_object() && json.contains("taskId") ? "taskId" : "id");
    const auto words  = words_of(object_in(status, "message"), more);
    const auto with   = [&](Json body, const char* name) {
        if (!words.empty()) body[name] = words;
        return body;
    };
    if (state == "working") return said("report", with({{"state", "working"}}, "text"), matter);
    if (state == "input-required") return said("report", with({{"state", "waits"}, {"for", "answer"}}, "text"), matter);
    if (state == "auth-required") return said("report", with({{"state", "waits"}, {"for", "grant"}}, "text"), matter);
    if (state == "rejected") return said("decline", with(Json::object(), "why"), matter);
    if (state == "canceled" || state == "failed") return said("withdraw", with(Json::object(), "why"), matter);
    if (state == "completed") {
        auto results = words;
        if (const auto artifacts = json.find("artifacts"); artifacts != json.end() && artifacts->is_array())
            for (const auto& one : *artifacts)
                if (const auto its = words_of(one, more); !its.empty()) results += (results.empty() ? "" : "\n") + its;
        return said("deliver", {{"text", results}}, matter);
    }
    return {};    // `submitted`, `unknown`: nothing was said that is not known
}

std::string A2a::write(const openanet::Said& s) {
    const auto body = Json::parse(s.body, nullptr, false);
    if (!body.is_object()) return {};
    const auto text = text_in(body, "text"), why = text_in(body, "why");
    if (s.kind == "propose" || s.kind == "say") {
        auto one = message("user", s.kind == "propose" ? text_in(body, "what") : text, s.matter);
        if (s.kind == "propose") one.erase("taskId"), one["messageId"] = s.matter;
        return Json{{"jsonrpc", "2.0"}, {"id", s.matter}, {"method", "message/send"}, {"params", {{"message", std::move(one)}}}}.dump();
    }
    if (s.kind == "accept") return task(s.matter, "working", {}).dump();
    if (s.kind == "decline") return task(s.matter, "rejected", why).dump();
    if (s.kind == "withdraw") return task(s.matter, "canceled", why).dump();
    if (s.kind == "report") return task(s.matter, text_in(body, "state") == "waits" ? (text_in(body, "for") == "grant" ? "auth-required" : "input-required") : "working", text).dump();
    if (s.kind == "deliver") {
        auto out = task(s.matter, "completed", {});
        out["artifacts"] = Json::array({{{"artifactId", s.matter}, {"parts", Json::array({{{"kind", "text"}, {"text", text}}})}}});
        return out.dump();
    }
    return {};    // that a delivery holds has no word there
}

}  // namespace luban::oanet
