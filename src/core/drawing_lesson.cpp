#include "core/drawing_lesson.h"
#include "core/text.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <numbers>
#include <utility>

namespace buddy::lesson {
namespace {
using json = nlohmann::json;
using Point = std::array<double, 3>;
constexpr std::string_view opening = "<buddy_canvas>", closing = "</buddy_canvas>";
constexpr double width = 576, height = 352;

bool number(const json& value, double lo, double hi) {
    if (!value.is_number()) return false;
    const double n = value.get<double>();
    return std::isfinite(n) && n >= lo && n <= hi;
}
bool string(const json& value, std::size_t max) {
    if (!value.is_string()) return false;
    const auto& s = value.get_ref<const std::string&>();
    return s.size() <= max && !text::trim_ascii(s).empty() &&
        std::none_of(s.begin(), s.end(), [](unsigned char c) { return c < 32 || c == 127; });
}
bool xy(const json& a, size_t pos) {
    return number(a[pos], 0, width) && number(a[pos+1], 0, height);
}

bool wireframe(const json& a, bool cube, std::vector<overlay::Command>& drawing) {
    // Mesh coordinates are in local units. An orthographic projection gives all edges of a
    // rigid object the same scale. The three unit axes use precisely the same transform.
    if (a.size() != (cube ? 7 : 9) || !xy(a, 1) || !number(a[3], 1, 250) ||
        !number(a[4], -360, 360) || !number(a[5], -360, 360) || !a[6].is_boolean()) return false;
    const double yaw = a[4].get<double>() * std::numbers::pi / 180;
    const double pitch = a[5].get<double>() * std::numbers::pi / 180;
    auto project = [&](Point p) {
        const double x = p[0]*std::cos(yaw) + p[2]*std::sin(yaw);
        const double z = -p[0]*std::sin(yaw) + p[2]*std::cos(yaw);
        return std::array<double,2>{a[1].get<double>() + a[3].get<double>()*x,
            a[2].get<double>() - a[3].get<double>()*(p[1]*std::cos(pitch) - z*std::sin(pitch))};
    };
    std::vector<Point> vertices;
    auto edge = [&](size_t i, size_t j) {
        const auto p = project(vertices[i]), q = project(vertices[j]);
        drawing.emplace_back(overlay::Line{p[0], p[1], q[0], q[1]});
    };
    if (cube) {
        for (int i = 0; i < 8; ++i)
            vertices.push_back({i & 1 ? 1.0 : -1.0, i & 2 ? 1.0 : -1.0, i & 4 ? 1.0 : -1.0});
        for (size_t i = 0; i < 8; ++i)
            for (size_t bit : {1u, 2u, 4u}) if (!(i & bit)) edge(i, i | bit);
    } else {
        if (!a[7].is_array() || a[7].size() < 2 || a[7].size() > 40 ||
            !a[8].is_array() || a[8].empty() || a[8].size() > 58) return false;
        for (const auto& p : a[7]) {
            if (!p.is_array() || p.size() != 3 ||
                !std::all_of(p.begin(), p.end(), [](const json& v){ return number(v,-4,4); })) return false;
            vertices.push_back(p.get<Point>());
        }
        for (const auto& pair : a[8]) {
            if (!pair.is_array() || pair.size() != 2) return false;
            for (const auto& i : pair)
                if (!i.is_number_unsigned() || i.get<std::uint64_t>() >= vertices.size()) return false;
            edge(pair[0].get<size_t>(), pair[1].get<size_t>());
        }
    }
    if (a[6].get<bool>()) {
        const auto origin = project({});
        for (size_t i = 0; i < 3; ++i) {
            Point axis{}; axis[i] = 1.45;
            const auto tip = project(axis);
            drawing.emplace_back(overlay::Arrow{origin[0],origin[1],tip[0],tip[1]});
            drawing.emplace_back(overlay::Label{tip[0]+2,tip[1],std::string(1,"XYZ"[i])});
        }
    }
    return true;
}

std::optional<IllustratedStep> read_step(const json& obj) {
    if (!obj.is_object() || obj.size() != 2 || !obj.contains("say") || !string(obj["say"], 512) ||
        !obj.contains("draw") || !obj["draw"].is_array() || obj["draw"].empty() ||
        obj["draw"].size() > overlay::kMaxCommands) return {};
    IllustratedStep step;
    step.caption = obj["say"].get<std::string>();
    for (const auto& a : obj["draw"]) {
        if (!a.is_array() || a.empty() || !a[0].is_string()) return {};
        const auto& type = a[0].get_ref<const std::string&>();
        auto& out = step.drawing;
        if ((type == "line" || type == "arrow") && a.size() == 5 && xy(a,1) && xy(a,3)) {
            if (type == "line") out.emplace_back(overlay::Line{a[1],a[2],a[3],a[4]});
            else out.emplace_back(overlay::Arrow{a[1],a[2],a[3],a[4]});
        } else if (type == "box" && a.size() == 5 && xy(a,1) && number(a[3],1,width) && number(a[4],1,height)) {
            out.emplace_back(overlay::Highlight{a[1],a[2],a[3],a[4]});
        } else if (type == "circle" && a.size() == 4 && xy(a,1) && number(a[3],1,height/2)) {
            out.emplace_back(overlay::Circle{a[1],a[2],a[3]});
        } else if (type == "text" && a.size() == 4 && xy(a,1) && string(a[3],120)) {
            out.emplace_back(overlay::Label{a[1],a[2],a[3].get<std::string>()});
        } else if (type == "path" && a.size() == 2 && a[1].is_array() && a[1].size()>=2 && a[1].size()<=32) {
            const auto& points = a[1];
            for (size_t i=0;i<points.size();++i) {
                const auto& p = points[i];
                if (!p.is_array() || p.size()!=2 || !xy(p,0)) return {};
                if (i) out.emplace_back(overlay::Line{points[i-1][0],points[i-1][1],p[0],p[1]});
            }
        } else if (type == "right_triangle" && a.size() == 3 && number(a[1],0.001,100000) && number(a[2],0.001,100000)) {
            const double base = a[1], rise = a[2];
            const double scale = std::min(350/base,220/rise);
            const double x = (width-base*scale)/2, y = (height+rise*scale)/2;
            const double right = x+base*scale, top = y-rise*scale;
            out.emplace_back(overlay::Line{x,y,right,y});
            out.emplace_back(overlay::Line{x,y,x,top});
            out.emplace_back(overlay::Line{x,top,right,y});
            auto label = [&](double lx,double ly,double value) {
                char buffer[48];
                const auto result = std::to_chars(buffer,buffer+sizeof(buffer),value,std::chars_format::general,6);
                out.emplace_back(overlay::Label{lx,ly,std::string(buffer,result.ptr)});
            };
            label((x+right)/2,y+5,base);
            label(x-42,(y+top)/2,rise);
            label((x+right)/2+9,(top+y)/2-20,std::hypot(base,rise));
        } else if (type == "flow" && a.size() == 2 && a[1].is_array() && a[1].size()>=2 && a[1].size()<=6) {
            const auto& stages = a[1];
            const double gap = 284.0/static_cast<double>(stages.size());
            for (size_t i=0;i<stages.size();++i) {
                if (!string(stages[i],32)) return {};
                const double y = 26+gap*i;
                out.emplace_back(overlay::Highlight{98,y,380,35});
                out.emplace_back(overlay::Label{108,y+6,stages[i].get<std::string>()});
                if (i+1<stages.size()) out.emplace_back(overlay::Arrow{288,y+36,288,y+gap-2});
            }
        } else if ((type == "mesh" || type == "cube") && wireframe(a,type=="cube",out)) {
            step.rotatable = true;
        } else return {};
        if (out.size() > overlay::kMaxCommands) return {};
    }
    step.source = obj;
    return step;
}
}  // namespace

Walkthrough parse_drawing(std::string_view plan) {
    if (plan.empty() || plan.size() > max_plan_bytes) return {};
    plan = text::trim_ascii(plan);
    if (const auto pos = plan.find(opening); pos != plan.npos && !plan.starts_with("{")) {
        plan = text::trim_ascii(plan.substr(pos+opening.size()));
        if (!plan.ends_with(closing)) return {};
        plan = text::trim_ascii(plan.substr(0,plan.size()-closing.size()));
    } else if (plan.starts_with("```json") && plan.ends_with("```") && plan.size()>=10) {
        plan = text::trim_ascii(plan.substr(7,plan.size()-10));
    }
    // Limit nesting before constructing a DOM from untrusted model output.
    int depth = 0;
    bool quoted = false, escaped = false;
    for (char c : plan) {
        if (escaped) { escaped = false; continue; }
        if (quoted && c == '\\') { escaped = true; continue; }
        if (c == '"') quoted = !quoted;
        if (!quoted && (c == '[' || c == '{') && ++depth > 12) return {};
        if (!quoted && (c == ']' || c == '}') && --depth < 0) return {};
    }
    const auto obj = json::parse(plan,nullptr,false);
    if (!obj.is_object() || obj.size()!=1 || !obj.contains("steps") || !obj["steps"].is_array() ||
        obj["steps"].empty() || obj["steps"].size()>8) return {};
    Walkthrough result;
    for (const auto& entry : obj["steps"]) {
        auto step = read_step(entry);
        if (!step) return {};
        result.push_back(std::move(*step));
    }
    return result;
}

nlohmann::json drawing_schema() {
    const json n = {{"type","number"}}, s = {{"type","string"}}, b = {{"type","boolean"}}, idx = {{"type","integer"}};
    auto list = [](json item,int min,int max) -> json {
        return {{"type","array"},{"items",std::move(item)},{"minItems",min},{"maxItems",max}};
    };
    auto command = [](const char* name, std::initializer_list<json> args) -> json {
        json fields = json::array({json{{"const",name}}});
        for (const auto& arg : args) fields.push_back(arg);
        return {{"type","array"},{"prefixItems",fields},
                {"minItems",fields.size()},{"maxItems",fields.size()}};
    };
    const json shape = {{"anyOf",json::array({command("line",{n,n,n,n}),command("arrow",{n,n,n,n}),
        command("circle",{n,n,n}),command("box",{n,n,n,n}),command("text",{n,n,s}),
        command("path",{list(list(n,2,2),2,32)}),command("right_triangle",{n,n}),command("flow",{list(s,2,6)}),command("cube",{n,n,n,n,n,b}),
        command("mesh",{n,n,n,n,n,b,list(list(n,3,3),2,40),list(list(idx,2,2),1,58)})})}};
    const json step = {{"type","object"},{"properties",{{"say",s},{"draw",list(shape,1,32)}}},
        {"required",{"say","draw"}},{"additionalProperties",false}};
    return {{"type","object"},{"properties",{{"steps",list(step,1,8)}}},{"required",{"steps"}},{"additionalProperties",false}};
}

Walkthrough illustrate_pointer(Steps steps) {
    Walkthrough result;
    for (auto& s : steps) result.push_back({std::move(s.caption), draw_pointer(s.memory), std::move(s.memory), {}, false});
    return result;
}
bool rotate(IllustratedStep& step, int degrees) {
    if (!step.rotatable) return false;
    auto obj = step.source;
    for (auto& a : obj["draw"]) if (a[0] == "cube" || a[0] == "mesh")
        a[4] = std::remainder(a[4].get<double>() + degrees, 360.0);
    auto rotated = read_step(obj);
    if (!rotated) return false;
    step = std::move(*rotated);
    return true;
}
bool text_only(std::string_view question) {
    const auto s = text::to_lower_ascii(question);
    for (const auto phrase : {"text only","text-only","don't draw","do not draw","no diagram","without a diagram","no drawing"})
        if (s.find(phrase) != s.npos) return true;
    return false;
}
bool asks_to_draw(std::string_view question, bool has_scene) {
    const auto s = text::to_lower_ascii(question);
    auto contains = [&](std::string_view word) {
        size_t at = 0;
        while ((at = s.find(word,at)) != s.npos) {
            const auto end = at + word.size();
            if ((!at || !text::is_ascii_alnum(s[at-1])) && (end == s.size() || !text::is_ascii_alnum(s[end]))) return true;
            at = end;
        }
        return false;
    };
    for (const auto word : {"draw","drawing","diagram","sketch","illustrate","visualize","visualise","plot","graph","chart","flowchart","rotate"})
        if (contains(word)) return true;
    if (has_scene) for (const auto word : {"double","halve","resize","turn","move","add","remove","swap","replace",
                                         "reverse","update","label","change","highlight","extend"})
        if (contains(word)) return true;
    return false;
}
std::string DrawingStream::feed(std::string_view piece) {
    if (!started_) {
        tail_.append(piece);
        const auto at = tail_.find(opening);
        if (at == tail_.npos) {
            size_t keep = std::min(tail_.size(),opening.size()-1);
            while (keep && !std::string_view(tail_).ends_with(opening.substr(0,keep))) --keep;
            std::string visible = tail_.substr(0,tail_.size()-keep);
            tail_.erase(0,tail_.size()-keep);
            return visible;
        }
        started_ = true;
        std::string visible = tail_.substr(0,at);
        std::string pending = std::move(tail_);
        feed(std::string_view(pending).substr(at+opening.size()));
        return visible;
    }
    if (piece.size() > max_plan_bytes + closing.size() - body_.size()) oversized_ = true;
    if (!oversized_) body_.append(piece);
    return {};
}
std::string DrawingStream::finish() { return started_ ? std::string{} : std::exchange(tail_,{}); }
std::string_view DrawingStream::plan() const {
    auto body = text::trim_ascii(body_);
    if (oversized_ || !body.ends_with(closing)) return {};
    body.remove_suffix(closing.size());
    return text::trim_ascii(body);
}
}  // namespace buddy::lesson
