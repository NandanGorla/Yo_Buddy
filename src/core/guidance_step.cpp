#include "core/guidance_step.h"

#include <stdexcept>
#include <string>

namespace buddy::guidance {

namespace {

// Field-level validators -------------------------------------------------------

static void require_string(const nlohmann::json& j, const char* key,
                            std::size_t max_len, std::string& out, bool required = false) {
    auto it = j.find(key);
    if (it == j.end()) {
        if (required) throw std::invalid_argument(std::string("missing field: ") + key);
        out.clear();
        return;
    }
    if (!it->is_string())
        throw std::invalid_argument(std::string("field must be a string: ") + key);
    const std::string& s = it->get_ref<const std::string&>();
    if (s.size() > max_len)
        throw std::invalid_argument(std::string("field too long: ") + key);
    out = s;
}

static int require_int(const nlohmann::json& j, const char* key, int min_val, int max_val) {
    auto it = j.find(key);
    if (it == j.end())
        throw std::invalid_argument(std::string("missing field: ") + key);
    if (!it->is_number_integer())
        throw std::invalid_argument(std::string("field must be an integer: ") + key);
    int v = it->get<int>();
    if (v < min_val || v > max_val)
        throw std::invalid_argument(std::string("field out of range: ") + key);
    return v;
}

} // namespace

GuidanceStep parse_step(const nlohmann::json& j) {
    if (!j.is_object())
        throw std::invalid_argument("guidance step must be a JSON object");

    GuidanceStep s;

    s.element_id = require_int(j, "element_id", 0, 9999);

    require_string(j, "instruction", 1000, s.instruction, /*required=*/true);
    if (s.instruction.empty())
        throw std::invalid_argument("instruction must not be empty");

    require_string(j, "highlight", 32, s.highlight);
    // validate highlight value
    if (!s.highlight.empty() &&
        s.highlight != "circle" &&
        s.highlight != "arrow"  &&
        s.highlight != "highlight") {
        throw std::invalid_argument("highlight must be: \"\", \"circle\", \"arrow\", or \"highlight\"");
    }

    require_string(j, "expect", 500, s.expect);
    require_string(j, "why",    500, s.why);

    return s;
}

GuidanceStep parse_step(std::string_view json_text) {
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(json_text);
    } catch (const nlohmann::json::parse_error& ex) {
        throw std::invalid_argument(std::string("invalid JSON: ") + ex.what());
    }
    return parse_step(j);
}

}  // namespace buddy::guidance
