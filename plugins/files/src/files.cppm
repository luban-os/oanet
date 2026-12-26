// luban.oanet.files: a criterion for what can be told by looking at files (openanet 5.4): which are there, what each is by
// its digest, and which words are in it.
export module luban.oanet.files;

import std;
export import openlifa.openanet.criterion;

export namespace luban::oanet {

class Files final : public openanet::Criterion {
public:
    std::string      about() const override;
    openanet::Sample sample(bool holds) const override;
    openanet::Judged judge(const openanet::Result& result, const std::string& conditions) override;
};

}  // namespace luban::oanet

module :private;

import luban.oself;
import nlohmann.json;

namespace luban::oanet {

namespace {

using Json = nlohmann::ordered_json;

std::string_view text_of(const openanet::File& file) { return {reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()}; }

}  // namespace

std::string Files::about() const {
    return "whether files are there and are what is said: {\"files\": {\"<name>\": {\"digest\": \"<SHA-256>\", \"has\": [\"<text>\"], \"has-not\": [\"<text>\"]}}, \"only\": true}";
}

openanet::Sample Files::sample(bool holds) const {
    const std::string text = holds ? "it holds\n" : "it does not\n";
    return {.result = {.files = {{.name = "a", .bytes = {text.begin(), text.end()}}}}, .conditions = R"({"files":{"a":{"has":["it holds"]}},"only":true})"};
}

openanet::Judged Files::judge(const openanet::Result& result, const std::string& conditions) {
    using openanet::Finding;
    const auto json  = Json::parse(conditions, nullptr, false);
    const auto files = json.is_object() ? json.find("files") : json.end();
    if (files == json.end() || !files->is_object() || files->empty()) return {.found = Finding::unclear, .why = "no conditions this criterion reads"};
    for (auto it = files->begin(); it != files->end(); ++it) {
        const auto file = std::ranges::find(result.files, it.key(), &openanet::File::name);
        if (file == result.files.end()) return {.found = Finding::fail, .why = std::format("{} is not there", it.key())};
        const auto text = text_of(*file);
        for (auto is = it->begin(); it->is_object() && is != it->end(); ++is) {
            if (is.key() == "digest") {
                if (!is->is_string() || is->get<std::string>() != oself::sha256(text)) return {.found = Finding::fail, .why = std::format("{} is another file", it.key())};
            } else if ((is.key() == "has" || is.key() == "has-not") && is->is_array()) {
                for (const auto& word : *is)
                    if (word.is_string() && text.contains(word.get_ref<const std::string&>()) != (is.key() == "has"))
                        return {.found = Finding::fail, .why = std::format("{} {} `{}`", it.key(), is.key() == "has" ? "has not" : "has", word.get<std::string>())};
            } else {
                return {.found = Finding::unclear, .why = std::format("`{}` is no condition this criterion knows", is.key())};    // it is not passed over
            }
        }
    }
    if (json.value("only", Json(false)) == Json(true) && result.files.size() != files->size()) return {.found = Finding::fail, .why = "there are other files"};
    return {.found = Finding::pass, .why = "all of it holds"};
}

}  // namespace luban::oanet
