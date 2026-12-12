#include "core/element_grounding.h"

#include <algorithm>
#include <cstdint>
#include <limits>

#include "core/text.h"

namespace buddy::grounding {
namespace {
using Wide = std::int64_t;

Wide end(int origin, int extent) { return static_cast<Wide>(origin) + extent; }

bool valid(PixelRect r) {
    return r.width > 0 && r.height > 0 &&
           end(r.x,r.width) <= std::numeric_limits<int>::max() &&
           end(r.y,r.height) <= std::numeric_limits<int>::max();
}

bool contains(PixelRect outer, PixelRect inner) {
    return valid(inner) && inner.x >= outer.x && inner.y >= outer.y &&
           end(inner.x,inner.width) <= end(outer.x,outer.width) &&
           end(inner.y,inner.height) <= end(outer.y,outer.height);
}

bool same_geometry(PixelRect a, PixelRect b) {
    const auto width = std::max<Wide>(0, std::min(end(a.x,a.width),end(b.x,b.width)) - std::max(a.x,b.x));
    const auto height = std::max<Wide>(0, std::min(end(a.y,a.height),end(b.y,b.height)) - std::max(a.y,b.y));
    const auto smaller = std::min(static_cast<Wide>(a.width)*a.height, static_cast<Wide>(b.width)*b.height);
    // Require substantial overlap and similar sizes, not just nested boxes.
    return static_cast<long double>(width)*height >= static_cast<long double>(smaller)*0.85L &&
           static_cast<long double>(std::max(static_cast<Wide>(a.width)*a.height, static_cast<Wide>(b.width)*b.height))
               <= static_cast<long double>(smaller)*2.0L;
}

PixelRect rect(const GroundedElement& e) { return {e.x,e.y,e.width,e.height}; }
}  // namespace

std::vector<GroundedElement> merge_observation(PixelRect crop, int width, int height,
    std::span<const GroundedElement> uia, std::span<const GroundedElement> ocr,
    std::span<const GroundedElement> vision) {
    constexpr std::size_t max_elements = 256;
    std::vector<GroundedElement> out;
    if (!valid(crop) || width <= 0 || height <= 0) return out;

    auto add = [&](std::span<const GroundedElement> source, bool local, const char* name) {
        for (const auto& e : source) {
            if (out.size() >= max_elements) return;
            const auto label = text::trim_ascii(e.label);
            if (label.empty()) continue;
            auto r = rect(e);
            if (local) {
                if (!contains({0,0,width,height},r)) continue;
                const Wide x0 = static_cast<Wide>(r.x)*crop.width/width;
                const Wide y0 = static_cast<Wide>(r.y)*crop.height/height;
                const Wide x1 = (end(r.x,r.width)*crop.width+width-1)/width;
                const Wide y1 = (end(r.y,r.height)*crop.height+height-1)/height;
                r = {static_cast<int>(crop.x+x0), static_cast<int>(crop.y+y0),
                     static_cast<int>(x1-x0), static_cast<int>(y1-y0)};
            }
            if (!contains(crop,r)) continue;
            const auto normalized = text::to_lower_ascii(label);
            if (local && std::any_of(out.begin(), out.end(), [&](const auto& seen) {
                    return seen.source != name && text::to_lower_ascii(seen.label) == normalized &&
                           same_geometry(r,rect(seen));
                })) continue;
            out.push_back({static_cast<int>(out.size()+1), std::string(label), r.x, r.y,
                           r.width, r.height, name, e.control});
        }
    };
    add(uia,false,"uia");
    add(ocr,true,"ocr");
    add(vision,true,"vision");
    return out;
}

}  // namespace buddy::grounding
