#include "core/drawing_lesson.h"
#include "core/canvas_shape.h"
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

bool wireframe(json& a, bool cube, bool standalone, std::vector<overlay::Command>& drawing) {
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
        // Model units are often mistaken for pixels. Fit a lone solid using
        // its 3D radius, so turning it never changes the zoom. Preserve scale
        // relative to other objects when the scene is a composition.
        if (standalone) {
            double radius = a[6].get<bool>() ? 1.45 : 0;
            for (const auto& p : vertices)
                radius = std::max(radius, std::hypot(p[0],p[1],p[2]));
            const double cx = a[1], cy = a[2];
            const double room = std::min({cx, width-cx, cy, height-cy}) - (a[6].get<bool>() ? 24 : 12);
            if (radius < 0.001 || room < 32) return false;
            const double pixels = radius * a[3].get<double>();
            if (pixels < 96 || pixels > room)
                a[3] = std::min(250.0, room * 0.92 / radius);
        }
        for (const auto& pair : a[8]) {
            if (!pair.is_array() || pair.size() != 2) return false;
            for (const auto& i : pair)
                if (!i.is_number_unsigned() || i.get<std::uint64_t>() >= vertices.size()) return false;
            const auto i = pair[0].get<size_t>(), j = pair[1].get<size_t>();
            if (vertices[i] == vertices[j]) return false;
            edge(i,j);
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

// Marks run clockwise from the top. Fractional positions place a pointer
// between adjacent marks. Keep both lengths clear of the number ring.
bool dial(const json& a, overlay::Drawing& out) {
    if (a.size() != 4 || !a[1].is_number_unsigned() || !number(a[1],2,16)) return false;
    const auto count = a[1].get<int>();
    if (!number(a[2],0,count) || !number(a[3],0,count)) return false;
    constexpr double cx = width/2, cy = height/2;
    const auto point = [=](double mark, double radius) {
        const double angle = mark * 2 * std::numbers::pi / count;
        return std::array<double,2>{cx + radius*std::sin(angle), cy - radius*std::cos(angle)};
    };
    out.emplace_back(overlay::Circle{cx,cy,154});
    for (int i=1; i<=count; ++i) {
        const auto [x,y] = point(i,130);
        out.emplace_back(overlay::Label{x-(i<10 ? 5.5 : 11),y-10,std::to_string(i)});
    }
    for (int i : {2,3}) {
        const auto [x,y] = point(a[i], i==2 ? 72 : 108);
        out.emplace_back(overlay::Line{cx,cy,x,y});
    }
    out.emplace_back(overlay::Circle{cx,cy,4});
    return true;
}

// Place range markers using the same cell boundaries as the items they refer to.
bool sequence(const json& a, std::vector<overlay::Command>& out) {
    if (a.size() != 7 || !a[1].is_array() || a[1].size() < 2 || a[1].size() > 12 ||
        !string(a[3],40) || !string(a[6],40)) return false;
    const auto& items = a[1];
    for (const auto index : {2,4,5})
        if (!a[index].is_number_unsigned() || a[index] >= items.size()) return false;
    if (a[4] > a[5]) return false;

    std::array<double,13> edges{};
    constexpr double glyph = 11;
    double cell_width = 38;
    for (size_t i = 0; i < items.size(); ++i) {
        if (!string(items[i],32)) return false;
        const auto length = items[i].get_ref<const std::string&>().size();
        edges[i+1] = edges[i] + std::max(38.0, glyph*length + 16);
        cell_width = std::max(cell_width, std::max(38.0, glyph*length + 16));
    }
    const double total = edges[items.size()];
    if (cell_width > width-24) return false;
    auto label = [&](double center, double y, const json& value) {
        const auto& name = value.get_ref<const std::string&>();
        const double extent = glyph*name.size();
        const double x = std::clamp(center-extent/2, 8.0, width-extent-8);
        out.emplace_back(overlay::Label{x,y,name});
    };
    const auto focus = a[2].get<size_t>();
    if (total <= width-24) {
        const double left = (width-total)/2;
        for (size_t i = 0; i < items.size(); ++i) {
            const double cell = edges[i+1]-edges[i];
            out.emplace_back(overlay::Highlight{left+edges[i],145,cell,44});
            label(left+edges[i]+cell/2,157,items[i]);
        }
        const double mark = left+(edges[focus]+edges[focus+1])/2;
        label(mark,85,a[3]);
        out.emplace_back(overlay::Arrow{mark,110,mark,142});
        const double start = left+edges[a[4].get<size_t>()];
        const double end = left+edges[a[5].get<size_t>()+1];
        out.emplace_back(overlay::Line{start,196,start,208});
        out.emplace_back(overlay::Line{start,208,end,208});
        out.emplace_back(overlay::Line{end,208,end,196});
        label((start+end)/2,218,a[6]);
        return true;
    }

    constexpr double top = 44, row_height = 264;
    const double cell_height = row_height/static_cast<double>(items.size());
    const double focus_extent = glyph*a[3].get_ref<const std::string&>().size();
    const double range_extent = glyph*a[6].get_ref<const std::string&>().size();
    const double group_width = focus_extent + 12 + cell_width + 20 + range_extent;
    const bool side_labels_fit = group_width <= width-16;
    const double left = side_labels_fit
        ? (width-group_width)/2 + focus_extent + 12
        : (width-cell_width)/2;
    const double right = left+cell_width;
    const double bracket = right+8;
    for (size_t i = 0; i < items.size(); ++i) {
        const double y = top+cell_height*static_cast<double>(i);
        out.emplace_back(overlay::Highlight{left,y,cell_width,cell_height});
        label(left+cell_width/2,y+(cell_height-18)/2,items[i]);
    }
    const double focus_y = top+cell_height*(static_cast<double>(focus)+0.5);
    if (side_labels_fit) {
        const double focus_left = (width-group_width)/2;
        label(focus_left+focus_extent/2,focus_y-9,a[3]);
        out.emplace_back(overlay::Arrow{focus_left+focus_extent+2,focus_y,
                                        left-2,focus_y});
    } else {
        label(width/2,8,a[3]);
        out.emplace_back(overlay::Arrow{left-24,focus_y,left-2,focus_y});
    }
    const double start = top+cell_height*static_cast<double>(a[4].get<size_t>());
    const double end = top+cell_height*static_cast<double>(a[5].get<size_t>()+1);
    out.emplace_back(overlay::Line{right,start,bracket,start});
    out.emplace_back(overlay::Line{bracket,start,bracket,end});
    out.emplace_back(overlay::Line{right,end,bracket,end});
    if (side_labels_fit)
        out.emplace_back(overlay::Label{bracket+12,(start+end)/2-9,a[6].get<std::string>()});
    else
        label(width/2,top+row_height+4,a[6]);
    return true;
}

constexpr size_t max_step_actions = 8;
constexpr size_t max_scene_actions = 128;

std::optional<IllustratedStep> read_step(json obj, size_t first_animated_action, std::string* error) {
    if (!obj.is_object() || obj.size() != (obj.contains("actions") ? 3u : 2u) ||
        !obj.contains("say") || !string(obj["say"], 512) ||
        !obj.contains("draw") || !obj["draw"].is_array() || obj["draw"].empty() ||
        obj["draw"].size() > overlay::kMaxCommands) return {};
    IllustratedStep step;
    step.caption = obj["say"].get<std::string>();
    std::vector<std::pair<size_t, size_t>> spans;
    for (auto& a : obj["draw"]) {
        if (!a.is_array() || a.empty() || !a[0].is_string()) return {};
        const auto& type = a[0].get_ref<const std::string&>();
        auto& out = step.drawing;
        const auto begin = out.size();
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
        } else if (type == "sequence") {
            // For a partition the model can name the surviving side. Expand
            // it to the same inclusive indices used by ordinary ranges.
            if (a.size()==6 && a[1].is_array() && a[1].size()<=12 &&
                a[2].is_number_unsigned() && a[2]<a[1].size()) {
                const auto focus = a[2].get<size_t>();
                const bool left = a[4]=="left";
                if (left ? focus==0 : (a[4]!="right" || focus+1==a[1].size())) return {};
                a[4] = left ? 0 : focus+1;
                a.insert(a.begin()+5, left ? focus-1 : a[1].size()-1);
            }
            if (!sequence(a,out)) return {};
        } else if (type == "dial") {
            if (!dial(a,out)) return {};
        } else if ((type == "flow" || type == "cycle") && a.size() == 2 &&
                   a[1].is_array() && a[1].size()>=2 && a[1].size()<=6) {
            const auto& stages = a[1];
            const double gap = 284.0/static_cast<double>(stages.size());
            constexpr double left = 98, top = 26, box_width = 380, box_height = 35;
            for (size_t i=0;i<stages.size();++i) {
                if (!string(stages[i],32)) return {};
                const double y = top+gap*i;
                out.emplace_back(overlay::Highlight{left,y,box_width,box_height});
                out.emplace_back(overlay::Label{left+10,y+6,stages[i].get<std::string>()});
                if (i+1<stages.size()) out.emplace_back(overlay::Arrow{288,y+36,288,y+gap-2});
            }
            if (type == "cycle") {
                constexpr double right = left + box_width, outside = right + 42;
                constexpr double first_mid = top + box_height / 2;
                const double last_mid = first_mid + gap * static_cast<double>(stages.size()-1);
                out.emplace_back(overlay::Line{right,last_mid,outside,last_mid});
                out.emplace_back(overlay::Line{outside,last_mid,outside,first_mid});
                out.emplace_back(overlay::Arrow{outside,first_mid,right,first_mid});
            }
        } else if ((type == "mesh" || type == "cube") && wireframe(a,type=="cube",obj["draw"].size()==1,out)) {
            step.rotatable = true;
        } else return {};
        if (out.size() > overlay::kMaxCommands) return {};
        spans.emplace_back(begin, out.size());
    }
    if (obj.contains("actions")) {
        const auto& actions = obj["actions"];
        if (!actions.is_array() || actions.empty() || actions.size() > max_scene_actions) return {};
        for (size_t i = 0; i < actions.size(); ++i) {
            if (i == first_animated_action) step.frames.push_back(step.drawing);
            if (!apply_shape_action(step.drawing, spans, actions[i])) {
                if (error) *error = "Invalid shape action " + actions[i].dump().substr(0,160) +
                    ". Use existing zero-based draw indices and keep the resulting bounds on the canvas.";
                return {};
            }
            if (i >= first_animated_action) step.frames.push_back(step.drawing);
        }
    }
    step.source = std::move(obj);
    return step;
}

bool is_word_char(char c) {
    return text::is_ascii_alnum(static_cast<unsigned char>(c));
}

bool is_negated_before(std::string_view lower, size_t pos) {
    if (pos >= 4 && lower.substr(pos - 4, 4) == "non-") return true;
    if (pos >= 3 && lower.substr(pos - 3, 3) == "un-") return true;
    size_t clause_start = pos;
    const size_t floor_pos = pos > 40 ? pos - 40 : 0;
    while (clause_start > floor_pos) {
        const char prev = lower[clause_start - 1];
        if (prev == '.' || prev == '!' || prev == '?' || prev == ';' ||
            prev == ':' || prev == ',' || prev == '\n' || prev == '\r' || prev == '(') {
            break;
        }
        --clause_start;
    }
    const std::string_view window = lower.substr(clause_start, pos - clause_start);
    int words_checked = 0;
    size_t i = window.size();
    while (i > 0 && words_checked < 4) {
        while (i > 0 && !is_word_char(window[i - 1]) && window[i - 1] != '\'') --i;
        if (i == 0) break;
        const size_t end = i;
        while (i > 0 && (is_word_char(window[i - 1]) || window[i - 1] == '\'')) --i;
        const std::string_view w = window.substr(i, end - i);
        ++words_checked;
        if (w == "no" || w == "not" || w == "never" || w == "neither" || w == "nor" ||
            w == "without" || w == "don't" || w == "dont" || w == "doesn't" ||
            w == "didn't" || w == "cannot" || w == "can't" || w == "won't" ||
            w == "avoid" || w == "non" || w == "instead") {
            return true;
        }
    }
    return false;
}

bool contains_non_negated_term(std::string_view lower,
                               std::initializer_list<std::string_view> terms) {
    for (const auto term : terms) {
        size_t at = 0;
        while ((at = lower.find(term, at)) != lower.npos) {
            const size_t end = at + term.size();
            const bool left_ok = (at == 0 || !is_word_char(lower[at - 1]));
            const bool right_ok = (end == lower.size() || !is_word_char(lower[end]));
            if (left_ok && right_ok && !is_negated_before(lower, at)) return true;
            at = end;
        }
    }
    return false;
}

bool wants_partial_overlap(std::string_view lower) {
    return contains_non_negated_term(lower, {
        "overlap", "overlaps", "overlapping", "overlapped",
        "intersect", "intersects", "intersecting", "intersection",
        "shared area", "shared region", "shared space", "shared zone",
        "shared part", "shared portion", "shared coverage", "shared section",
        "common area", "common region", "common zone", "common to both", "in common",
        "inside both", "within both", "covered by both", "reached by both",
        "belongs to both", "belong to both", "in both"
    });
}

bool wants_shared_marker(std::string_view lower) {
    if (contains_non_negated_term(lower, {
            "in their intersection", "in the intersection",
            "inside their intersection", "inside the intersection",
            "represents the intersection", "represent the intersection",
            "in their overlap", "in the overlap",
            "inside their overlap", "inside the overlap",
            "represents the overlap", "represent the overlap",
            "in their shared", "in the shared",
            "inside their shared", "inside the shared",
            "in the common", "in their common",
            "common to both", "in common",
            "inside both", "within both", "in both",
            "covered by both", "reached by both",
            "belongs to both", "belong to both"})) {
        return true;
    }
    const bool has_marker_cue = contains_non_negated_term(lower, {
        "put", "place", "mark", "marker", "plot", "spot", "dot", "pin", "star", "symbol"
    });
    const bool has_region_cue = contains_non_negated_term(lower, {
        "intersection", "overlap", "overlapping", "shared", "common", "both"
    });
    return has_marker_cue && has_region_cue;
}

bool wants_unequal_radii(std::string_view lower) {
    return contains_non_negated_term(lower, {
        "different-sized", "different sized", "different sizes", "different size",
        "different radii", "different radius", "different radiuses",
        "unequal", "unequal-sized", "unequal sized", "unequal sizes", "unequal radii",
        "varying sizes", "varying radii", "distinct sizes", "distinct radii",
        "one larger and one smaller", "one large and one small",
        "one big and one small", "one bigger and one smaller",
        "one circle larger", "one circle smaller", "one circle bigger",
        "larger circle and a smaller", "bigger circle and a smaller",
        "smaller circle and a larger", "smaller circle and a bigger",
        "large circle and a small", "small circle and a large",
        "big circle and a small", "small circle and a big",
        "larger than the other", "smaller than the other", "bigger than the other"
    });
}

std::string prev_word(std::string_view text, size_t pos) {
    size_t i = pos;
    while (i > 0 && !is_word_char(text[i - 1])) --i;
    const size_t end = i;
    while (i > 0 && is_word_char(text[i - 1])) --i;
    return std::string(text.substr(i, end - i));
}

bool is_marker_named_in(std::string_view raw_text, std::string_view lower_text,
                        std::string_view token_lower) {
    if (token_lower.empty() || token_lower.size() > 24) return false;
    size_t at = 0;
    while ((at = lower_text.find(token_lower, at)) != lower_text.npos) {
        const size_t end = at + token_lower.size();
        const bool left_ok = (at == 0 || !is_word_char(lower_text[at - 1]));
        const bool right_ok = (end == lower_text.size() || !is_word_char(lower_text[end]));
        if (left_ok && right_ok) {
            const bool quoted = (at > 0 && end < lower_text.size()) &&
                ((lower_text[at - 1] == '\'' && lower_text[end] == '\'') ||
                 (lower_text[at - 1] == '"' && lower_text[end] == '"'));
            // Skip lowercase indefinite article "a" unless explicitly quoted or capitalized.
            if (token_lower == "a" && !quoted && at < raw_text.size() && raw_text[at] == 'a') {
                at = end;
                continue;
            }
            // Check 1-2 words before the token for placement cues vs region-naming nouns.
            size_t scan = quoted ? at - 1 : at;
            while (scan > 0 && lower_text[scan - 1] == ' ') --scan;
            const std::string w1 = prev_word(lower_text, scan);
            size_t w1_start = scan;
            while (w1_start > 0 && is_word_char(lower_text[w1_start - 1])) --w1_start;
            while (w1_start > 0 && lower_text[w1_start - 1] == ' ') --w1_start;
            const std::string w2 = prev_word(lower_text, w1_start);
            auto is_region_noun = [](std::string_view w) {
                return w == "set" || w == "sets" || w == "circle" || w == "circles" ||
                       w == "region" || w == "regions" || w == "area" || w == "areas" ||
                       w == "zone" || w == "zones" || w == "labeled" || w == "labelled" ||
                       w == "named" || w == "called";
            };
            auto is_place_cue = [](std::string_view w) {
                return w == "put" || w == "place" || w == "mark" || w == "plot" ||
                       w == "spot" || w == "point" || w == "marker" || w == "dot" ||
                       w == "symbol" || w == "pin" || w == "star" || w == "letter";
            };
            if (!is_region_noun(w1) && !is_region_noun(w2)) {
                if (is_place_cue(w1) ||
                    ((w1 == "a" || w1 == "an" || w1 == "the") && is_place_cue(w2))) {
                    return true;
                }
                if (quoted) return true;
            }
        }
        at = end;
    }
    return false;
}

struct LabelBox {
    double left, top, right, bottom;
    double cx, cy;
};

LabelBox label_bounds(const overlay::Label& label) {
    // Matches ui/css/panel.css: font: 18px var(--bd-font-mono); dominant-baseline: text-before-edge;
    const double w = canvas_label_width(label.text);
    constexpr double h = canvas_label_height;
    return {label.x, label.y, label.x + w, label.y + h, label.x + w * 0.5, label.y + h * 0.5};
}

bool point_in_circle(double px, double py, const overlay::Circle& c, double margin) {
    return c.radius > margin && std::hypot(px - c.x, py - c.y) <= c.radius - margin;
}

bool label_in_circle(const overlay::Label& label, const overlay::Circle& c) {
    const auto b = label_bounds(label);
    if (!point_in_circle(b.cx, b.cy, c, 3.0)) return false;
    return point_in_circle(b.left + 1.0, b.top + 2.0, c, 1.0) &&
           point_in_circle(b.right - 1.0, b.top + 2.0, c, 1.0) &&
           point_in_circle(b.left + 1.0, b.bottom - 2.0, c, 1.0) &&
           point_in_circle(b.right - 1.0, b.bottom - 2.0, c, 1.0);
}

bool circle_in_circle(const overlay::Circle& inner, const overlay::Circle& outer) {
    return outer.radius > inner.radius + 2.0 &&
           std::hypot(inner.x - outer.x, inner.y - outer.y) + inner.radius <= outer.radius - 2.0;
}

bool line_strictly_in_circle(const overlay::Line& line, const overlay::Circle& c) {
    const double len = std::hypot(line.x2 - line.x1, line.y2 - line.y1);
    if (len < 3.0) return false;
    const double mx = (line.x1 + line.x2) * 0.5;
    const double my = (line.y1 + line.y2) * 0.5;
    return point_in_circle(mx, my, c, 2.0) &&
           point_in_circle(line.x1, line.y1, c, 1.5) &&
           point_in_circle(line.x2, line.y2, c, 1.5);
}

bool segments_cross(const overlay::Line& a, const overlay::Line& b, double& ix, double& iy,
                    bool include_endpoints = false) {
    const double rx = a.x2 - a.x1;
    const double ry = a.y2 - a.y1;
    const double sx = b.x2 - b.x1;
    const double sy = b.y2 - b.y1;
    const double denom = rx * sy - ry * sx;
    if (std::abs(denom) < 1e-6) return false;
    const double qpx = b.x1 - a.x1;
    const double qpy = b.y1 - a.y1;
    const double t = (qpx * sy - qpy * sx) / denom;
    const double u = (qpx * ry - qpy * rx) / denom;
    if (t < 0 || t > 1 || u < 0 || u > 1) return false;
    if (!include_endpoints && (t == 0 || t == 1 || u == 0 || u == 1)) return false;
    ix = a.x1 + t * rx;
    iy = a.y1 + t * ry;
    return true;
}

bool point_in_box(double px, double py, const overlay::Highlight& box, double margin) {
    return box.width > 2 * margin && box.height > 2 * margin &&
           px >= box.x + margin && px <= box.x + box.width - margin &&
           py >= box.y + margin && py <= box.y + box.height - margin;
}

bool label_in_box(const overlay::Label& label, const overlay::Highlight& box) {
    const auto b = label_bounds(label);
    return point_in_box(b.cx, b.cy, box, 2.0) &&
           point_in_box(b.left + 1.0, b.top + 2.0, box, 1.0) &&
           point_in_box(b.right - 1.0, b.bottom - 2.0, box, 1.0);
}

std::string round_str(double v) {
    char buf[32];
    const auto res = std::to_chars(buf, buf + sizeof(buf), std::round(v * 10.0) / 10.0,
                                   std::chars_format::general, 6);
    return std::string(buf, res.ptr);
}

// A single supplied list, a focus and a requested subset form a complete sequence
// request. Leave compound scenes and other representations to the general schema.
json focused_range_items(std::string_view question) {
    const auto open = question.find('[');
    const auto close = question.find(']', open);
    if (open == question.npos || close == question.npos || question.find('[', open+1) != question.npos)
        return {};
    const auto lower = text::to_lower_ascii(question);
    if (!contains_non_negated_term(lower, {"midpoint", "middle item", "middle value", "middle element",
                                           "ordered row", "ordered list", "in order"}) ||
        !contains_non_negated_term(lower, {"remain", "remaining", "still in", "still need",
                                           "keep", "select", "highlight", "highlighted", "selected range"}))
        return {};
    if (contains_non_negated_term(lower, {"plot", "graph", "chart", "tree", "alongside", "also draw",
                                          "and draw", "then draw", "walkthrough", "each step", "all steps",
                                          "step by step", "step-by-step"})) return {};
    auto items = json::parse(question.substr(open, close-open+1), nullptr, false);
    if (!items.is_array() || items.size() < 2 || items.size() > 12) return {};
    for (auto& item : items) {
        if (item.is_number()) item = item.dump();
        if (!string(item,32)) return {};
    }
    return items;
}

// Only constrain a single explicitly requested layout. Keep free-form
// drawings, compositions and step-by-step explanations available.
enum class Layout { Free, Row, Partition, Cycle, Dial };

Layout requested_layout(std::string_view question, const json& items) {
    const auto s = text::to_lower_ascii(question);
    if (!items.empty()) {
        if (items.size() >= 3 && items.size()%2 == 1 &&
            contains_non_negated_term(s, {"midpoint","middle value","middle element"}) &&
            contains_non_negated_term(s, {"compare","comparing","comparison"}) &&
            contains_non_negated_term(s, {"remain","remaining"})) return Layout::Partition;
        return Layout::Row;
    }
    if (contains_non_negated_term(s, {"also draw","and draw","then draw","alongside","side by side",
                                      "walkthrough","each step","steps","step by step","step-by-step",
                                      "plot","graph","update","change","move","rotate"})) return Layout::Free;
    if (contains_non_negated_term(s, {"cycle","cyclic process","closed loop"}) &&
        contains_non_negated_term(s, {"returns","return","back to","repeats","repeat"})) return Layout::Cycle;
    if (contains_non_negated_term(s, {"analog clock","analogue clock","clock face"}) &&
        contains_non_negated_term(s, {"hand","hands"}) &&
        !contains_non_negated_term(s, {"seconds","second hand","24-hour"})) return Layout::Dial;
    return Layout::Free;
}

std::string validate_step_relationships(const IllustratedStep& step, std::string_view question,
                                        bool check_final_intent) {
    const std::string q_lower = text::to_lower_ascii(question);
    const std::string c_lower = text::to_lower_ascii(step.caption);
    const bool need_overlap = wants_partial_overlap(c_lower) ||
                              (check_final_intent && wants_partial_overlap(q_lower));
    const bool need_unequal = wants_unequal_radii(c_lower) ||
                              (check_final_intent && wants_unequal_radii(q_lower));
    if (!need_overlap && !need_unequal) return {};

    std::vector<overlay::Circle> all_circles;
    std::vector<overlay::Highlight> boxes;
    std::vector<overlay::Label> labels;
    std::vector<overlay::Line> lines;
    double max_radius = 0;
    for (const auto& cmd : step.drawing) {
        if (const auto* c = std::get_if<overlay::Circle>(&cmd)) {
            all_circles.push_back(*c);
            max_radius = std::max(max_radius, c->radius);
        } else if (const auto* b = std::get_if<overlay::Highlight>(&cmd)) {
            boxes.push_back(*b);
        } else if (const auto* l = std::get_if<overlay::Label>(&cmd)) {
            labels.push_back(*l);
        } else if (const auto* ln = std::get_if<overlay::Line>(&cmd)) {
            lines.push_back(*ln);
        }
    }

    // Separate regional circles from small point-marker dots (including a dot at a line crossing).
    const bool asks_for_circle_regions =
        contains_non_negated_term(q_lower, {"circle", "circles", "disk", "disks", "ring", "rings", "region", "regions", "area", "areas", "zone", "zones", "set", "sets"}) ||
        contains_non_negated_term(c_lower, {"circle", "circles", "disk", "disks", "ring", "rings", "region", "regions", "area", "areas", "zone", "zones", "set", "sets"});
    const bool line_diagram_dots = lines.size() >= 2 && max_radius <= 12.0 &&
        (all_circles.size() == 1 || !asks_for_circle_regions);

    std::vector<overlay::Circle> regions;
    std::vector<overlay::Circle> dots;
    for (const auto& c : all_circles) {
        if (line_diagram_dots ||
            (all_circles.size() >= 3 && c.radius <= 8.0 && c.radius < max_radius * 0.25)) {
            dots.push_back(c);
        } else {
            regions.push_back(c);
        }
    }

    if (regions.empty() && boxes.empty()) {
        // A dot at a line crossing is a point marker, not a filled region.
        if (lines.size() == 2 && dots.size() == 1 && need_overlap &&
            (contains_non_negated_term(c_lower, {"intersection", "crossing"}) ||
             (check_final_intent && contains_non_negated_term(q_lower, {"intersection", "crossing"}))) &&
            (contains_non_negated_term(c_lower, {"dot"}) ||
             (check_final_intent && contains_non_negated_term(q_lower, {"dot"})))) {
            double x = 0, y = 0;
            if (!segments_cross(lines[0], lines[1], x, y, true) ||
                std::hypot(x - dots[0].x, y - dots[0].y) > dots[0].radius) {
                return "Place the dot at the point where the two drawn segments cross.";
            }
        }
        return {};
    }

    const bool need_marker = need_overlap &&
                             (wants_shared_marker(c_lower) ||
                              (check_final_intent && wants_shared_marker(q_lower)));
    const bool need_x = need_marker && check_final_intent &&
        (is_marker_named_in(question, q_lower, "x") ||
         contains_non_negated_term(q_lower, {"a large x", "a small x", "with x", "an x"}));

    std::vector<const overlay::Label*> named_markers;
    if (need_marker) {
        for (const auto& lbl : labels) {
            const std::string tl = text::to_lower_ascii(text::trim_ascii(lbl.text));
            if ((need_x && tl == "x") || is_marker_named_in(step.caption, c_lower, tl) ||
                (check_final_intent && is_marker_named_in(question, q_lower, tl))) {
                named_markers.push_back(&lbl);
            }
        }
    }

    if (regions.size() >= 2) {
        auto radii_differ = [](const overlay::Circle& a, const overlay::Circle& b) {
            return std::abs(a.radius - b.radius) > 1e-6;
        };

        if (!need_overlap && need_unequal) {
            for (size_t i = 0; i < regions.size(); ++i) {
                for (size_t j = i + 1; j < regions.size(); ++j) {
                    if (radii_differ(regions[i], regions[j])) return {};
                }
            }
            return "The drawn circles have equal radii (r=" +
                   round_str(regions[0].radius) + "), but different-sized circles were requested. "
                   "Make one circle clearly larger than the other.";
        }

        std::vector<std::pair<size_t, size_t>> pairs;
        for (size_t i = 0; i < regions.size(); ++i) {
            for (size_t j = i + 1; j < regions.size(); ++j) {
                const auto& a = regions[i];
                const auto& b = regions[j];
                const double d = std::hypot(b.x - a.x, b.y - a.y);
                const double min_r = std::min(a.radius, b.radius);
                const double min_margin = std::min(10.0, 0.2 * min_r);
                if ((a.radius + b.radius) - d >= min_margin &&
                    d - std::abs(a.radius - b.radius) >= min_margin) {
                    pairs.emplace_back(i, j);
                }
            }
        }
        if (pairs.empty()) {
            const auto& a = regions[0];
            const auto& b = regions[1];
            const double d = std::hypot(b.x - a.x, b.y - a.y);
            const double sum_r = a.radius + b.radius;
            const double diff_r = std::abs(a.radius - b.radius);
            std::string msg = "Circles at (" + round_str(a.x) + "," + round_str(a.y) + ") r=" +
                round_str(a.radius) + " and (" + round_str(b.x) + "," + round_str(b.y) + ") r=" +
                round_str(b.radius) + " are " + round_str(d) + " units apart ";
            if (d >= sum_r - 1e-6) {
                msg += std::abs(d - sum_r) < 1.0
                    ? "(== r1 + r2, so they only touch at one point with no shared interior)."
                    : "(> r1 + r2 = " + round_str(sum_r) + ", so they are separated).";
            } else if (d <= diff_r + std::min(10.0, 0.2 * std::min(a.radius, b.radius))) {
                msg += "(<= |r1 - r2| + margin, so one sits inside the other instead of partially overlapping).";
            } else {
                msg += "(overlap width " + round_str(sum_r - d) + " is too narrow).";
            }
            msg += " Move centers so |r1 - r2| < distance < r1 + r2 with a wide shared interior.";
            return msg;
        }
        if (need_unequal) {
            std::vector<std::pair<size_t, size_t>> sized_pairs;
            for (const auto& p : pairs) {
                if (radii_differ(regions[p.first], regions[p.second])) sized_pairs.push_back(p);
            }
            if (sized_pairs.empty()) {
                const auto& a = regions[pairs[0].first];
                const auto& b = regions[pairs[0].second];
                return "Circles at (" + round_str(a.x) + "," + round_str(a.y) + ") r=" +
                       round_str(a.radius) + " and (" + round_str(b.x) + "," + round_str(b.y) +
                       ") r=" + round_str(b.radius) + " have equal radii, but "
                       "different-sized circles were requested. Make one circle clearly larger "
                       "than the other while keeping |r1 - r2| < distance < r1 + r2.";
            }
            pairs = std::move(sized_pairs);
        }
        if (need_marker) {
            auto in_pair = [&](const auto& pred) {
                for (const auto& [i, j] : pairs) {
                    if (pred(regions[i], regions[j])) return true;
                }
                return false;
            };
            if (!named_markers.empty()) {
                for (const auto* nm : named_markers) {
                    // A model can label a hand-drawn X as well. Check both representations
                    // when the two strokes cross next to that label.
                    double cross_x = 0, cross_y = 0;
                    const auto bounds = label_bounds(*nm);
                    const bool labelled_cross = need_x && text::to_lower_ascii(nm->text) == "x" &&
                        lines.size() == 2 && segments_cross(lines[0], lines[1], cross_x, cross_y) &&
                        std::hypot(cross_x - bounds.cx, cross_y - bounds.cy) <= bounds.bottom - bounds.top;
                    const bool ok = in_pair([&](const overlay::Circle& a, const overlay::Circle& b) {
                        if (!label_in_circle(*nm, a) || !label_in_circle(*nm, b)) return false;
                        return !labelled_cross || std::all_of(lines.begin(), lines.end(), [&](const auto& line) {
                            return line_strictly_in_circle(line, a) && line_strictly_in_circle(line, b);
                        });
                    });
                    if (!ok) {
                        if (labelled_cross) return "Use one X in the shared area. Keep every stroke tip and the whole label inside both circles.";
                        return "Marker '" + nm->text + "' at (" + round_str(nm->x) + "," +
                               round_str(nm->y) + ") is not strictly inside both overlapping circles. "
                               "Place its ~11x18-per-char box cleanly inside their shared interior.";
                    }
                }
            } else {
                const bool any_label = !need_x && std::any_of(labels.begin(), labels.end(), [&](const auto& lbl) {
                    return in_pair([&](const overlay::Circle& a, const overlay::Circle& b) {
                        return label_in_circle(lbl, a) && label_in_circle(lbl, b);
                    });
                });
                const bool any_dot = !need_x && std::any_of(dots.begin(), dots.end(), [&](const auto& dot) {
                    return in_pair([&](const overlay::Circle& a, const overlay::Circle& b) {
                        return circle_in_circle(dot, a) && circle_in_circle(dot, b);
                    });
                });
                bool has_any_crossing = false;
                bool cross_inside = false;
                for (size_t li = 0; li < lines.size(); ++li) {
                    for (size_t lj = li + 1; lj < lines.size(); ++lj) {
                        double ix = 0, iy = 0;
                        if (!segments_cross(lines[li], lines[lj], ix, iy)) continue;
                        has_any_crossing = true;
                        const bool inside_both = in_pair([&](const overlay::Circle& a, const overlay::Circle& b) {
                            return point_in_circle(ix, iy, a, 2.0) && point_in_circle(ix, iy, b, 2.0) &&
                                   line_strictly_in_circle(lines[li], a) && line_strictly_in_circle(lines[li], b) &&
                                   line_strictly_in_circle(lines[lj], a) && line_strictly_in_circle(lines[lj], b);
                        });
                        if (inside_both) {
                            cross_inside = true;
                            break;
                        }
                    }
                    if (cross_inside) break;
                }
                const bool any_short_line = !need_x && !has_any_crossing && std::any_of(lines.begin(), lines.end(), [&](const auto& ln) {
                    return in_pair([&](const overlay::Circle& a, const overlay::Circle& b) {
                        return std::hypot(ln.x2 - ln.x1, ln.y2 - ln.y1) <= 45.0 &&
                               line_strictly_in_circle(ln, a) && line_strictly_in_circle(ln, b);
                    });
                });
                if (!any_label && !any_dot && !cross_inside && !any_short_line) {
                    return "No visible marker lies inside the shared interior of both overlapping circles. "
                           "Place the marker cleanly inside both circles.";
                }
            }
        }
        return {};
    }

    if (!need_overlap) {
        if (regions.size() == 1 && need_unequal) {
            return "At least two different-sized circles are required for this explanation.";
        }
        return {};
    }

    if (regions.empty() && boxes.size() >= 2) {
        std::vector<std::pair<size_t, size_t>> box_pairs;
        for (size_t i = 0; i < boxes.size(); ++i) {
            for (size_t j = i + 1; j < boxes.size(); ++j) {
                const auto& a = boxes[i];
                const auto& b = boxes[j];
                const double ix0 = std::max(a.x, b.x);
                const double iy0 = std::max(a.y, b.y);
                const double ix1 = std::min(a.x + a.width, b.x + b.width);
                const double iy1 = std::min(a.y + a.height, b.y + b.height);
                const double iw = ix1 - ix0;
                const double ih = iy1 - iy0;
                const bool a_contains_b = b.x >= a.x && b.y >= a.y &&
                    b.x + b.width <= a.x + a.width && b.y + b.height <= a.y + a.height;
                const bool b_contains_a = a.x >= b.x && a.y >= b.y &&
                    a.x + a.width <= b.x + b.width && a.y + a.height <= b.y + b.height;
                if (iw >= 10.0 && ih >= 10.0 && !a_contains_b && !b_contains_a) {
                    box_pairs.emplace_back(i, j);
                }
            }
        }
        if (box_pairs.empty()) {
            return "The drawn regions do not partially overlap with a non-nested shared area.";
        }
        if (need_marker) {
            auto in_box_pair = [&](const overlay::Label& lbl) {
                for (const auto& [i, j] : box_pairs) {
                    if (label_in_box(lbl, boxes[i]) && label_in_box(lbl, boxes[j])) return true;
                }
                return false;
            };
            if (!named_markers.empty()) {
                for (const auto* nm : named_markers) {
                    if (!in_box_pair(*nm)) {
                        return "Marker '" + nm->text + "' is not strictly inside both overlapping regions.";
                    }
                }
            } else if (std::none_of(labels.begin(), labels.end(), in_box_pair)) {
                return "No visible marker lies inside the shared area of the overlapping regions.";
            }
        }
        return {};
    }

    return "At least two partially overlapping regions are required for this explanation.";
}
}  // namespace

Walkthrough parse_drawing(std::string_view plan) {
    return parse_drawing(plan, {}, nullptr);
}

Walkthrough parse_drawing(std::string_view plan, std::string_view question, std::string* error, const json& displayed) {
    auto fail = [&](std::string msg) -> Walkthrough {
        if (error) *error = std::move(msg);
        return {};
    };
    if (error) error->clear();
    if (plan.empty() || plan.size() > max_plan_bytes) return fail({});
    plan = text::trim_ascii(plan);
    if (const auto pos = plan.find(opening); pos != plan.npos && !plan.starts_with("{")) {
        plan = text::trim_ascii(plan.substr(pos+opening.size()));
        if (!plan.ends_with(closing)) return fail({});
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
        if (!quoted && (c == '[' || c == '{') && ++depth > 12) return fail({});
        if (!quoted && (c == ']' || c == '}') && --depth < 0) return fail({});
    }
    const auto obj = json::parse(plan,nullptr,false);
    if (!obj.is_object() || obj.size()!=1 || !obj.contains("steps") || !obj["steps"].is_array() ||
        obj["steps"].empty() || obj["steps"].size()>8) return fail({});
    Walkthrough result;
    for (auto entry : obj["steps"]) {
        if (!entry.is_object() || !entry.contains("draw") || !entry["draw"].is_array()) return fail({});
        if (entry.contains("actions") && (!entry["actions"].is_array() || entry["actions"].empty() ||
            entry["actions"].size() > max_step_actions)) return fail("Supply one to eight actions per step.");
        size_t first_action = 0;
        if (entry["draw"].empty()) {
            const auto& previous = result.empty() ? displayed : result.back().source;
            if (!previous.is_object() || !previous.contains("draw") || !entry.contains("actions"))
                return fail("An empty draw list needs an existing canvas scene and at least one action.");
            entry["draw"] = previous.at("draw");
            if (previous.contains("actions")) {
                auto history = previous.at("actions");
                first_action = history.size();
                if (first_action + entry["actions"].size() > max_scene_actions)
                    return fail("This scene has reached its edit limit. Supply a fresh draw list.");
                for (const auto& action : entry["actions"]) history.push_back(action);
                entry["actions"] = std::move(history);
            }
        }
        auto step = read_step(std::move(entry), first_action, error);
        if (!step) return {};
        result.push_back(std::move(*step));
    }
    const auto items = focused_range_items(question);
    const auto layout = requested_layout(question, items);
    if (layout == Layout::Cycle || layout == Layout::Dial) {
        if (result.size() != 1)
            return fail("Put the complete diagram in a single step so all its parts are visible together.");
        const auto& commands = result.back().source.at("draw");
        if (layout == Layout::Cycle && (commands.size()!=1 || commands[0][0]!="cycle"))
            return fail("Use one cycle command with the stages in order. The final stage connects back to the first.");
        if (layout == Layout::Dial && (commands.size()!=1 || commands[0][0]!="dial" || commands[0][1]!=12))
            return fail("Use one dial command with 12 divisions and both readings, short hand first, on the same face.");
    }
    if (!items.empty()) {
        const auto& commands = result.front().source.at("draw");
        if (result.size() != 1 || commands.size() != 1 || commands[0][0] != "sequence" || commands[0][1] != items)
            return fail("Use one sequence command with the supplied items in order. Set its focus and inclusive range indices.");

        // A well-formed range can still contradict its own narration. Only
        // enforce a side when the caption explicitly puts the selection there.
        const auto& row = commands[0];
        if (layout == Layout::Partition) {
            const auto mid = items.size()/2;
            if (row[2]!=mid || !((row[4]==0 && row[5]==mid-1) ||
                                 (row[4]==mid+1 && row[5]==items.size()-1)))
                return fail("Focus the middle cell. Select the entire surviving side after the comparison, excluding the focus.");
        }
        const auto caption = text::to_lower_ascii(result.front().caption);
        auto narrows_to = [&](std::string_view side) {
            for (const auto* prefix : {"remaining items are to the ", "remaining values are to the ",
                                      "keep the items to the ", "keep the values to the ",
                                      "narrowed to the values to the ", "narrowed to the items to the ",
                                      "remaining items lie to the ", "remaining values lie to the "}) {
                for (const auto* focus : {"midpoint", "focus", "pivot", "middle"}) {
                    auto claim = std::string(prefix) + std::string(side) + " of the " + focus;
                    if (contains_non_negated_term(caption, {claim})) return true;
                }
            }
            return false;
        };
        const bool right = narrows_to("right"), left = narrows_to("left");
        if (right != left) {
            const auto focus = row[2].get<size_t>();
            const auto start = row[4].get<size_t>();
            const auto end = row[5].get<size_t>();
            if ((right && start <= focus) || (left && end >= focus))
                return fail(right ?
                    "The caption puts the remaining items to the right of the focus. Set both inclusive range indices after the focus index." :
                    "The caption puts the remaining items to the left of the focus. Set both inclusive range indices before the focus index.");
        }
    }
    for (size_t i = 0; i < result.size(); ++i) {
        const bool is_last = (i + 1 == result.size());
        std::string rel_error = validate_step_relationships(result[i], question, is_last);
        if (!rel_error.empty()) return fail(std::move(rel_error));
    }
    return result;
}

nlohmann::json drawing_schema(std::string_view question) {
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
    const auto items = focused_range_items(question);
    auto item_schema = list(s,2,12);
    if (!items.empty()) {
        auto fields = json::array();
        for (const auto& item : items) fields.push_back({{"const", item}});
        item_schema = {{"type","array"},{"prefixItems",fields},{"minItems",items.size()},{"maxItems",items.size()}};
    }
    const auto layout = requested_layout(question, items);
    const json row = command("sequence",{item_schema,idx,s,idx,idx,s});
    const json cycle = command("cycle",{list(s,2,6)});
    json required;
    switch (layout) {
    case Layout::Row: required = row; break;
    case Layout::Partition:
        required = command("sequence",{item_schema, json{{"const",items.size()/2}}, json{{"const","Midpoint"}},
            json{{"enum",{"left","right"}}}, json{{"const","Remaining"}}});
        break;
    case Layout::Cycle: required = cycle; break;
    case Layout::Dial: required = command("dial",{json{{"const",12}},n,n}); break;
    case Layout::Free: break;
    }
    const json shape = {{"anyOf",json::array({command("line",{n,n,n,n}),command("arrow",{n,n,n,n}),
        command("circle",{n,n,n}),command("box",{n,n,n,n}),command("text",{n,n,s}),
        command("path",{list(list(n,2,2),2,32)}),command("right_triangle",{n,n}),
        command("flow",{list(s,2,6)}),cycle,command("dial",{idx,n,n}),
        row,command("cube",{n,n,n,n,n,b}),
        command("mesh",{n,n,n,n,n,b,list(list(n,3,3),2,40),list(list(idx,2,2),1,58)})})}};
    const bool single = layout != Layout::Free;
    const json action = {{"anyOf",json::array({command("move",{idx,n,n}),command("snap",{idx,idx}),
        command("resize",{idx,n,n,n,n}),command("radius",{idx,n}),command("swap",{idx,idx})})}};
    json step = {{"type","object"},{"properties",{{"say",s},{"draw",single ? list(required,1,1) : list(shape,0,32)}}},
        {"required",{"say","draw"}},{"additionalProperties",false}};
    if (!single) step["properties"]["actions"] = list(action,1,max_step_actions);
    return {{"type","object"},{"properties",{{"steps",list(step,1,single ? 1 : 8)}}},{"required",{"steps"}},{"additionalProperties",false}};
}

Walkthrough illustrate_pointer(Steps steps) {
    Walkthrough result;
    for (auto& s : steps) result.push_back({std::move(s.caption), draw_pointer(s.memory), std::move(s.memory), {}, false, {}});
    return result;
}
Walkthrough prepared_example(PreparedExample example) {
    if (example == PreparedExample::VectorProjection) {
        return parse_drawing(R"({"steps":[
            {"say":"Vector v starts at the origin and ends above the x-axis.","draw":[
                ["line",40,254,502,254],["line",72,300,72,44],["arrow",72,254,296,90],
                ["text",162,127,"v"],["text",480,264,"x"],["text",80,44,"y"]]},
            {"say":"The horizontal arrow is the projection onto x. The perpendicular arrow completes v.","draw":[
                ["line",40,254,502,254],["line",72,300,72,44],["arrow",72,254,296,90],
                ["arrow",72,254,296,254],["arrow",296,254,296,90],
                ["line",276,254,276,234],["line",276,234,296,234],
                ["text",162,127,"v"],["text",80,264,"projection"],["text",305,158,"perpendicular"],
                ["text",480,264,"x"],["text",80,44,"y"]]}
        ]})");
    }
    return parse_drawing(R"({"steps":[{"say":"Turn the cube left or right. Its local X and Z axes swing around Y while the world axes stay fixed.","draw":[
        ["cube",396,184,64,-35,26,true],
        ["arrow",136,184,212,207],["text",217,205,"X"],
        ["arrow",136,184,136,101],["text",141,94,"Y"],
        ["arrow",136,184,83,217],["text",67,218,"Z"],
        ["text",46,18,"World axes"],["text",306,18,"Local axes"]]}]})");
}
bool rotate(IllustratedStep& step, int degrees) {
    if (!step.rotatable) return false;
    auto obj = step.source;
    for (auto& a : obj["draw"]) if (a[0] == "cube" || a[0] == "mesh")
        a[4] = std::remainder(a[4].get<double>() + degrees, 360.0);
    const size_t previous_actions = obj.contains("actions") && !step.frames.empty()
        ? obj["actions"].size() - (step.frames.size()-1) : 0;
    auto rotated = read_step(obj, previous_actions, nullptr);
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
static bool mentions(std::string_view s, std::initializer_list<std::string_view> words) {
    for (const auto word : words) {
        size_t at = 0;
        while ((at = s.find(word,at)) != s.npos) {
            const auto end = at + word.size();
            if ((!at || !is_word_char(s[at-1])) && (end == s.size() || !is_word_char(s[end]))) return true;
            at = end;
        }
    }
    return false;
}

bool refers_to_cube(std::string_view question) {
    const auto s = text::to_lower_ascii(question);
    return mentions(s, {"cube", "axis", "axes", "rotation", "local x", "local y", "local z",
                        "world x", "world y", "world z", "this one", "that one", "the other one",
                        "the drawing", "this drawing", "the diagram", "this diagram", "selected arrow"}) ||
           (mentions(s, {"it", "that", "this", "they", "these", "those"}) &&
            mentions(s, {"move", "moved", "moving", "rotate", "rotates", "rotated", "turn", "turns",
                         "point", "fixed", "direction", "angle", "change", "spin", "stay"}));
}

bool asks_to_draw(std::string_view question, bool has_scene) {
    const auto s = text::to_lower_ascii(question);
    if (text_only(s)) return false;
    // Require a plan only for an explicit drawing or edit. Ordinary chat can
    // still illustrate an answer when the model judges a diagram useful.
    if (mentions(s, {"draw", "redraw", "illustrate", "visualize", "visualise"})) return true;
    const auto trimmed = text::trim_ascii(s);
    for (const std::string_view noun : {"drawing","diagram","sketch","plot","graph","chart","flowchart"}) {
        if (trimmed.starts_with(std::string(noun) + " ") ||
            (mentions(s, {noun}) && mentions(s, {"make", "create", "generate", "give me", "show me", "using", "with a"})))
            return true;
    }
    if (mentions(s, {"why","how","explain","what","which"})) return false;
    return mentions(s, {"rotate"}) || (has_scene && mentions(s,
        {"turn","move","double","halve","resize","snap","radius","grow","shrink","add","remove","swap",
         "replace","reverse","update","label","change","highlight","extend"}));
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
