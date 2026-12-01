#include "core/pointer_lesson.h"

#include <algorithm>
#include <charconv>
#include <cctype>
#include "core/text.h"

namespace buddy::lesson {
namespace {
constexpr size_t max_cells = 4, max_steps = 16;

bool letter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; }
bool digit(char c) { return c >= '0' && c <= '9'; }

bool variable_name(const std::string& name) {
    static constexpr std::string_view keywords =
        " alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t char32_t "
        "class compl concept const consteval constexpr constinit const_cast continue co_await co_return co_yield "
        "decltype default delete do double dynamic_cast else enum explicit export extern false float for friend "
        "goto if inline int long mutable namespace new noexcept not not_eq nullptr operator or or_eq private "
        "protected public register reinterpret_cast requires return short signed sizeof static static_assert "
        "static_cast struct switch template this thread_local throw true try typedef typeid typename union "
        "unsigned using virtual void volatile wchar_t while xor xor_eq ";
    return !name.empty() && keywords.find(" " + name + " ") == keywords.npos;
}

std::string lower_words(std::string_view input) {
    std::string result;
    for (unsigned char c : input) {
        if (std::isspace(c)) { if (!result.empty() && result.back() != ' ') result += ' '; }
        else result += static_cast<char>(std::tolower(c));
    }
    while (!result.empty() && (result.back() == '?' || result.back() == '.' || result.back() == ' ')) result.pop_back();
    return result;
}

std::string_view code_in(std::string_view input) {
    const bool tilde_fence = input.find("~~~") != input.npos;
    if (tilde_fence && input.find("```") != input.npos) return {};
    const auto fence = tilde_fence ? std::string_view("~~~") : std::string_view("```");
    auto start = input.find(fence);
    if (start != input.npos) {
        auto line = input.find('\n', start + 3);
        if (line == input.npos) return {};
        auto language = text::trim_ascii(input.substr(start+3, line-start-3));
        if (!language.empty() && language != "cpp" && language != "c++" && language != "cxx" && language != "c") return {};
        auto end = input.find(fence, line+1);
        if (end == input.npos || input.find(fence, end+3) != input.npos) return {};
        return input.substr(line+1, end-line-1);
    }
    start = input.find('`');
    if (start != input.npos) {
        auto end = input.find('`', start+1);
        if (end == input.npos || input.find('`', end+1) != input.npos) return {};
        return input.substr(start+1, end-start-1);
    }
    // Accept a question followed by a complete snippet. Preserve the entire snippet so
    // unsupported control flow or an unsupported expression rejects the whole drawing.
    auto split = input.find_first_of(":\n");
    if (split != input.npos) {
        auto prefix = lower_words(text::trim_ascii(input.substr(0, split)));
        if (prefix.starts_with("explain") || prefix.starts_with("draw") || prefix.starts_with("show") ||
            prefix.starts_with("what") || prefix.starts_with("can you")) return input.substr(split+1);
    }
    return input;
}

class Reader {
public:
    explicit Reader(std::string_view input) : rest_(input) { advance(0); }
    bool done() const { return rest_.empty(); }
    bool take(char c) {
        if (rest_.empty() || rest_.front() != c) return false;
        advance(1);
        return true;
    }
    std::string identifier() {
        if (rest_.empty() || !letter(rest_.front())) return {};
        size_t end = 1;
        while (end < rest_.size() && (letter(rest_[end]) || digit(rest_[end]))) ++end;
        if (end > 16) return {};
        std::string name(rest_.substr(0, end));
        advance(end);
        return name;
    }
    std::optional<int> integer() {
        if (rest_.empty()) return {};
        const bool positive = take('+');
        if (rest_.empty() || (positive && !digit(rest_.front()))) return {};
        const auto digits = rest_.substr(rest_.front() == '-' ? 1 : 0);
        if (digits.size() > 1 && digits[0] == '0' && digit(digits[1])) return {}; // octal is outside this lesson
        int n = 0;
        auto [end, error] = std::from_chars(rest_.data(), rest_.data()+rest_.size(), n);
        if (error != std::errc{}) return {};
        advance(static_cast<size_t>(end-rest_.data()));
        return n;
    }
private:
    void advance(size_t count) {
        rest_ = text::trim_ascii(rest_.substr(count));
        while (rest_.starts_with("//") || rest_.starts_with("/*")) {
            if (rest_.starts_with("//")) {
                auto end = rest_.find('\n');
                rest_ = end == rest_.npos ? std::string_view{} : rest_.substr(end+1);
            } else {
                auto end = rest_.find("*/", 2);
                if (end == rest_.npos) return;
                rest_.remove_prefix(end+2);
            }
            rest_ = text::trim_ascii(rest_);
        }
    }
    std::string_view rest_;
};

auto cell(Memory& state, const std::string& name) {
    return std::find_if(state.cells.begin(), state.cells.end(), [&](const Cell& v){ return v.name == name; });
}

Steps parse(std::string_view code, const Memory* previous) {
    Reader reader(code);
    Steps steps;
    Memory state;
    bool first = true;
    while (!reader.done()) {
        if (steps.size() >= max_steps) return {};
        const bool indirect = reader.take('*');
        auto name = reader.identifier();
        if (name.empty()) return {};
        if (first && name != "int" && previous) state = *previous;
        first = false;
        const bool declaration = name == "int" && !indirect;
        if (declaration && !reader.take('*')) {
            if (!state.pointer.empty()) return {};
            do {
                name = reader.identifier();
                if (!variable_name(name) || cell(state,name) != state.cells.end() ||
                    state.cells.size() == max_cells || !reader.take('=')) return {};
                auto value = reader.integer();
                if (!value) return {};
                state.cells.push_back({name, *value});
            } while (reader.take(','));
        } else {
            if (declaration) {
                name = reader.identifier();
                if (!variable_name(name) || !state.pointer.empty() || cell(state,name) != state.cells.end()) return {};
                state.pointer = name;
            }
            if (name != state.pointer || !reader.take('=')) return {};
            if (indirect) {
                auto value = reader.integer();
                auto target = cell(state, state.target);
                if (!value || target == state.cells.end()) return {};
                target->value = *value;
                steps.push_back({state, "Writing " + std::to_string(*value) + " through " + name +
                                 " sets " + target->name + " to " + std::to_string(*value) + "."});
            } else {
                if (!reader.take('&')) return {};
                state.target = reader.identifier();
                auto target = cell(state, state.target);
                if (target == state.cells.end()) return {};
                steps.push_back({state, name + (declaration ? " holds the address of " : " now points to ") +
                                 target->name + ", whose value is " + std::to_string(target->value) + "."});
            }
        }
        if (!reader.take(';')) return {};
    }
    return steps;
}
}  // namespace

Steps prepare_pointer(std::string_view question, const Memory* previous) {
    if (question.size() > 4096) return {};
    question = text::trim_ascii(question);
    const auto words = lower_words(question);
    if (words.find("don't draw") != words.npos || words.find("no diagram") != words.npos ||
        words.find("do not draw") != words.npos || words.find("text only") != words.npos) return {};
    if (previous) {
        for (const auto& var : previous->cells) {
            const std::string phrase = previous->pointer + " to " + var.name;
            if (words == lower_words("point " + phrase) || words == lower_words("reassign " + phrase) ||
                words == lower_words("what if " + previous->pointer + " points to " + var.name + " instead"))
                return parse(previous->pointer + " = &" + var.name + ";", previous);
        }
    }
    return parse(code_in(question), previous);
}

bool may_illustrate_answer(std::string_view question) {
    // An example in the answer is appropriate for a conceptual question. Never substitute
    // a model-written example for a user snippet that our small grammar could not read.
    if (question.size() > 512 || question.find_first_of(";=[]{}&*\n`") != question.npos) return false;
    auto words = lower_words(question);
    return words.find("pointer") != words.npos && words.find("mouse") == words.npos &&
           words.find("cursor pointer") == words.npos && words.find("text only") == words.npos &&
           words.find("no diagram") == words.npos && words.find("don't draw") == words.npos &&
           words.find("do not draw") == words.npos;
}

Steps pointer_example_in_answer(std::string_view reply, const Memory* previous) {
    if (reply.size() > 16384 || (reply.find("```") == reply.npos && reply.find("~~~") == reply.npos)) return {};
    const auto snippet = code_in(reply);
    if (snippet.size() > 4096) return {};
    return parse(snippet, previous);
}

std::vector<overlay::Command> draw_pointer(const Memory& memory) {
    using namespace overlay;
    constexpr int left = 32, top = 50, pointer_x = 52, cell_x = 292, first_y = 117, gap = 59;
    const double height = 86.0 + gap * memory.cells.size();
    std::vector<Command> drawing{Backdrop{left, top, 510, height}, Label{pointer_x, top + 14, "Pointer"},
                                 Label{cell_x, top + 14, "Variables"}};
    const double pointer_y = first_y + gap * (static_cast<double>(memory.cells.size())-1) / 2;
    drawing.emplace_back(Highlight{pointer_x, pointer_y-17, 156, 36});
    drawing.emplace_back(Label{pointer_x+9, pointer_y-12, memory.pointer});
    for (size_t i = 0; i < memory.cells.size(); ++i) {
        const auto& var = memory.cells[i];
        const double y = first_y + gap * static_cast<double>(i);
        drawing.emplace_back(Highlight{cell_x, y-22, 230, 47});
        drawing.emplace_back(Label{cell_x+9, y-20, var.name});
        drawing.emplace_back(Label{cell_x+9, y, std::to_string(var.value)});
        if (var.name == memory.target) drawing.emplace_back(Arrow{pointer_x+156, pointer_y, cell_x-2, y});
    }
    return drawing;
}
}  // namespace buddy::lesson
