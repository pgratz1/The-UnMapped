#include "viewer/layer_map_view.hpp"
#include "viewer/history_state.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/property_info.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>

#include "worldgen/inspect/matter_index.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/render.hpp"

namespace unmapped {

namespace {

constexpr double WHEEL_FACTOR = 1.25;
// P6-05b: the wheel zoom eases toward its target at this rate per second.
constexpr double ZOOM_EASE_RATE = 16.0;

// P6-05b: the smooth map shader (see layer_map_view.hpp). A tile texture is
// four strips of (w + 2 apron) x (h + 2 apron) texels side by side: 0 the
// raster RGB; 1 the bare colour RGB and the class (A: 0 land, 1 sea, 2
// lake); 2 the region (RG, little-endian) and the holder (BA); 3 the group
// (RG). UV covers strip 0's inner part.
constexpr const char* SMOOTH_SHADER = R"(
shader_type canvas_item;

uniform float zoom = 1.0;
uniform float smooth_t = 1.0;
uniform bool vector_on = false;
uniform int mode = 0;
uniform float realm_px = 2.0;
uniform float inner_px = 2.0;
uniform float class_blend = 1.0;
uniform float edge_long = 2.5;

// The cubic B-spline kernel (support -2 to 2) and its derivative.
float kern(float x) {
    float a = abs(x);
    if (a < 1.0) {
        return (4.0 - 6.0 * a * a + 3.0 * a * a * a) / 6.0;
    }
    if (a < 2.0) {
        float s = 2.0 - a;
        return s * s * s / 6.0;
    }
    return 0.0;
}
float dkern(float x) {
    float a = abs(x);
    float g = sign(x);
    if (a < 1.0) {
        return g * (-2.0 * a + 1.5 * a * a);
    }
    if (a < 2.0) {
        float s = 2.0 - a;
        return -g * 0.5 * s * s;
    }
    return 0.0;
}

vec4 catrom(float t) {
    float t2 = t * t;
    float t3 = t2 * t;
    return 0.5 * vec4(-t3 + 2.0 * t2 - t, 3.0 * t3 - 5.0 * t2 + 2.0, -3.0 * t3 + 4.0 * t2 + t, t3 - t2);
}
vec4 dcatrom(float t) {
    float t2 = t * t;
    return 0.5 * vec4(-3.0 * t2 + 4.0 * t - 1.0, 9.0 * t2 - 10.0 * t, -9.0 * t2 + 8.0 * t + 1.0, 3.0 * t2 - 2.0 * t);
}
vec4 bspline(float t) {
    float s = 1.0 - t;
    float t2 = t * t;
    float t3 = t2 * t;
    return vec4(s * s * s, 3.0 * t3 - 6.0 * t2 + 4.0, -3.0 * t3 + 3.0 * t2 + 3.0 * t + 1.0, t3) / 6.0;
}
vec4 dbspline(float t) {
    float s = 1.0 - t;
    return vec4(-s * s, 3.0 * t * t - 4.0 * t, -3.0 * t * t + 2.0 * t + 1.0, t * t) / 2.0;
}
int byte_of(float v) {
    return int(v * 255.0 + 0.5);
}
vec3 dim_of(vec3 c) {
    float l = (77.0 * c.r + 150.0 * c.g + 29.0 * c.b) * 255.0 / 256.0;
    return c * (l > 175.0 ? 10.0 / 16.0 : 12.0 / 16.0);
}

void fragment() {
    ivec2 tsize = textureSize(TEXTURE, 0);
    int sw = tsize.x / 4;
    vec2 p = UV * vec2(tsize);
    ivec2 pc = ivec2(floor(p));
    if (!vector_on) {
        COLOR = vec4(texelFetch(TEXTURE, pc, 0).rgb, 1.0);
    } else {
        vec2 q = p - 0.5;
        vec2 qf = floor(q);
        ivec2 b = ivec2(qf);
        vec2 f = q - qf;
        vec4 bx = bspline(f.x);
        vec4 by = bspline(f.y);
        // The class weights: cubic B-spline (class_blend 1), which removes the
        // stair steps' period, so a staircase reads as a straight or curved
        // edge; Catmull-Rom (class_blend 0) would keep a lone cell as a dot
        // but leaves a wobble along diagonal steps.
        vec4 cx = mix(catrom(f.x), bx, class_blend);
        vec4 cy = mix(catrom(f.y), by, class_blend);
        vec4 dx = mix(dcatrom(f.x), dbspline(f.x), class_blend);
        vec4 dy = mix(dcatrom(f.y), dbspline(f.y), class_blend);
        int key[16];
        int reg[16];
        int grp[16];
        vec3 col[16];
        float wc[16];
        vec2 gc[16];
        float wb[16];
        for (int j = 0; j < 4; j++) {
            for (int i = 0; i < 4; i++) {
                int k = j * 4 + i;
                ivec2 t = clamp(b + ivec2(i - 1, j - 1), ivec2(0), ivec2(sw - 1, tsize.y - 1));
                vec4 s1 = texelFetch(TEXTURE, t + ivec2(sw, 0), 0);
                vec4 s2 = texelFetch(TEXTURE, t + ivec2(2 * sw, 0), 0);
                vec4 s3 = texelFetch(TEXTURE, t + ivec2(3 * sw, 0), 0);
                int kind = byte_of(s1.a);
                int holder = byte_of(s2.b) + 256 * byte_of(s2.a);
                key[k] = kind != 0 ? kind : 3 + (mode == 2 ? holder : 0);
                reg[k] = byte_of(s2.r) + 256 * byte_of(s2.g);
                grp[k] = byte_of(s3.r) + 256 * byte_of(s3.g);
                col[k] = s1.rgb;
                wc[k] = cx[i] * cy[j];
                gc[k] = vec2(dx[i] * cy[j], cx[i] * dy[j]);
                wb[k] = bx[i] * by[j];
            }
        }
        // The class of the greatest interpolated weight (W) and the next (R).
        int kw = -1;
        int kr = -1;
        float sw_ = -1e9;
        float sr = -1e9;
        for (int k = 0; k < 16; k++) {
            bool seen = false;
            for (int m = 0; m < k; m++) {
                if (key[m] == key[k]) {
                    seen = true;
                }
            }
            if (seen) {
                continue;
            }
            float s = 0.0;
            for (int m = 0; m < 16; m++) {
                if (key[m] == key[k]) {
                    s += wc[m];
                }
            }
            if (s > sw_) {
                sr = sw_;
                kr = kw;
                sw_ = s;
                kw = key[k];
            } else if (s > sr) {
                sr = s;
                kr = key[k];
            }
        }
        vec3 cw = vec3(0.0);
        vec3 cr = vec3(0.0);
        float bw = 0.0;
        float br = 0.0;
        vec2 gw = vec2(0.0);
        vec2 gr = vec2(0.0);
        int grpw = 0;
        int grpr = 0;
        vec3 anyw = vec3(0.0);
        vec3 anyr = vec3(0.0);
        for (int k = 0; k < 16; k++) {
            if (key[k] == kw) {
                anyw = col[k];
                cw += wb[k] * col[k];
                bw += wb[k];
                gw += gc[k];
                grpw = grp[k];
            } else if (key[k] == kr) {
                cr += wb[k] * col[k];
                br += wb[k];
                gr += gc[k];
                grpr = grp[k];
                anyr = col[k];
            }
        }
        cw = bw > 1e-5 ? cw / bw : anyw;
        cr = br > 1e-5 ? cr / br : anyr;
        float dist = 1e6;
        if (kr >= 0) {
            dist = (sw_ - sr) * zoom / max(length(gw - gr), 1e-4);
            // Round 2: the edge between the two classes from a filter long
            // along the edge (edge_long cells of B-spline scale) and as
            // narrow as the B-spline across it, so a shore at a shallow
            // angle to the grid reads as a straight line while a strip one
            // cell wide keeps its width. The direction is the narrow
            // filter's gradient. Blended in from zoom 5 to 8 (below, the
            // ripple is under a pixel), and only within 1.5 cells of the
            // narrow filter's edge (the long filter moves it by less).
            float edge_mix = clamp((zoom - 5.0) / 3.0, 0.0, 1.0);
            vec2 g = gw - gr;
            float gl = length(g);
            if (edge_mix > 0.0 && gl > 1e-4 && (sw_ - sr) < 1.5 * gl) {
                vec2 nn = g / gl;
                vec2 tt = vec2(-nn.y, nn.x);
                float aw = 0.0;
                float ar = 0.0;
                float at = 0.0;
                vec2 daw = vec2(0.0);
                vec2 dar = vec2(0.0);
                vec2 dat = vec2(0.0);
                ivec2 bq = ivec2(floor(q + 0.5));
                for (int j = -6; j <= 6; j++) {
                    for (int i = -6; i <= 6; i++) {
                        vec2 d = vec2(bq + ivec2(i, j)) - q;
                        float dt = dot(d, tt) / edge_long;
                        float dn = dot(d, nn);
                        if (abs(dt) >= 2.0 || abs(dn) >= 2.0) {
                            continue;
                        }
                        float kt = kern(dt);
                        float kn = kern(dn);
                        float w = kt * kn;
                        vec2 dw = -(dkern(dt) * kn / edge_long * tt + kt * dkern(dn) * nn);
                        ivec2 t = clamp(bq + ivec2(i, j), ivec2(0), ivec2(sw - 1, tsize.y - 1));
                        int kind = byte_of(texelFetch(TEXTURE, t + ivec2(sw, 0), 0).a);
                        int key2 = kind;
                        if (kind == 0) {
                            vec4 s2 = texelFetch(TEXTURE, t + ivec2(2 * sw, 0), 0);
                            key2 = 3 + (mode == 2 ? byte_of(s2.b) + 256 * byte_of(s2.a) : 0);
                        }
                        at += w;
                        dat += dw;
                        if (key2 == kw) {
                            aw += w;
                            daw += dw;
                        } else if (key2 == kr) {
                            ar += w;
                            dar += dw;
                        }
                    }
                }
                if (at > 1e-4) {
                    // (aw - ar) / at and its gradient.
                    float diff = (aw - ar) / at;
                    vec2 dg = (daw - dar) / at - diff * dat / at;
                    float adist = diff * zoom / max(length(dg), 1e-4);
                    dist = mix(dist, adist, edge_mix);
                }
            }
            if (dist < 0.0) {
                // The long filter gives this point to the other class.
                int tk = kw; kw = kr; kr = tk;
                vec3 tc = cw; cw = cr; cr = tc;
                int tg = grpw; grpw = grpr; grpr = tg;
                dist = -dist;
            }
        }
        vec3 nearest = texelFetch(TEXTURE, pc + ivec2(sw, 0), 0).rgb;
        vec3 fillc = kr >= 0 ? mix(cr, cw, clamp(0.5 + dist, 0.0, 1.0)) : cw;
        fillc = mix(nearest, fillc, smooth_t);
        vec4 ink = vec4(0.0);
        if (mode == 2 && kw >= 3 && kr >= 3) {
            vec3 lc = grpw != grpr ? vec3(0.0) : dim_of(cw);
            ink = vec4(lc, clamp(realm_px * 0.5 + 0.5 - dist, 0.0, 1.0));
        }
        if (mode >= 1 && kw >= 3) {
            // The region of the greatest weight inside W and the next.
            int rw = -1;
            int rr = -1;
            float tw = -1e9;
            float tr = -1e9;
            for (int k = 0; k < 16; k++) {
                if (key[k] != kw || reg[k] == 0) {
                    continue;
                }
                bool seen = false;
                for (int m = 0; m < k; m++) {
                    if (key[m] == kw && reg[m] == reg[k]) {
                        seen = true;
                    }
                }
                if (seen) {
                    continue;
                }
                float s = 0.0;
                for (int m = 0; m < 16; m++) {
                    if (key[m] == kw && reg[m] == reg[k]) {
                        s += wc[m];
                    }
                }
                if (s > tw) {
                    tr = tw;
                    rr = rw;
                    tw = s;
                    rw = reg[k];
                } else if (s > tr) {
                    tr = s;
                    rr = reg[k];
                }
            }
            if (rr > 0) {
                vec2 g1 = vec2(0.0);
                vec2 g2 = vec2(0.0);
                for (int k = 0; k < 16; k++) {
                    if (key[k] == kw && reg[k] == rw) {
                        g1 += gc[k];
                    } else if (key[k] == kw && reg[k] == rr) {
                        g2 += gc[k];
                    }
                }
                float dr = (tw - tr) * zoom / max(length(g1 - g2), 1e-4);
                float cov = clamp(inner_px * 0.5 + 0.5 - dr, 0.0, 1.0);
                vec3 lc = mode == 1 ? vec3(0.0) : (kw == 3 ? cw * 0.5 : dim_of(cw));
                if (cov > ink.a) {
                    ink = vec4(lc, cov);
                }
            }
        }
        COLOR = vec4(mix(fillc, ink.rgb, ink.a), 1.0);
    }
}
)";
// P4-04 8.4 as changed by P4-05 12.1 F1: glyph cell size steps and the zoom
// below which small markers are left out.
constexpr double GLYPH_STEP_2 = 0.5;
constexpr double GLYPH_STEP_3 = 10.0;
constexpr double SMALL_HIDDEN_BELOW = 0.5;
// P4-05 12.3: the image is drawn as tiles of TILE x TILE cells.
constexpr int32_t TILE = 128;
// P4-05 5.5, 6.2: a click moves less than this many screen pixels; the
// dimming alpha (0.45 of 255); the frame and place colours.
constexpr float CLICK_SLOP = 4.0F;
constexpr uint8_t DIM_ALPHA = 115;
const godot::Color FRAME_GOLD(255.0F / 255.0F, 215.0F / 255.0F, 0.0F);
const godot::Color FRAME_PLACE(0.0F, 230.0F / 255.0F, 1.0F);
constexpr int32_t EVENT_PLACE_HALF = 12;  // half-size in glyph cells

}  // namespace

void LayerMapView::set_image(const godot::Ref<godot::Image>& image) {
    if (image.is_null()) {
        clear_image();
        return;
    }
    const godot::Vector2i size = image->get_size();
    const bool new_size = size != image_size_ || tiles_.empty();
    image_ = image;
    image_size_ = size;
    upload_tiles(!new_size);
    if (new_size) {
        fit_to_view();
    }
    queue_redraw();
}

void LayerMapView::upload_tiles(bool changed_only) {
    // P4-05 12.3: the image is shown as tiles of TILE x TILE cells, each its
    // own RGBA8 texture. Given the same size again (an image redrawn in
    // place), only the tiles whose bytes differ from those shown are
    // uploaded: a year change touches a few regions, while a whole-image
    // upload (4 MiB at 1024, converted from RGB8 by the engine) cost about
    // 3 ms each time and stalled for 170 ms once the renderer's staging
    // space ran out between frames.
    const auto usec = [] { return static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec()); };
    const int64_t t_start = usec();
    upload_times_ = {};
    godot::Ref<godot::Image> source = image_;
    if (source->get_format() != godot::Image::FORMAT_RGB8 || source->has_mipmaps()) {
        source = image_->duplicate();
        source->clear_mipmaps();
        source->convert(godot::Image::FORMAT_RGB8);
        changed_only = false;
    }
    const auto width = static_cast<std::size_t>(image_size_.x);
    const auto height = static_cast<std::size_t>(image_size_.y);
    const uint8_t* bytes = source->ptr();
    // P6-05 16: the land marks tint their cells first (draw_land_marks's
    // order), then (P6-03 18) the route overlay replaces its cells' bytes.
    const bool marks = !mark_cells_.empty() && mark_side_ == width && mark_side_ == height &&
                       mark_tints_.size() == mark_cells_.size() * 4U;
    // P6-08a 18: the land moods under the land marks.
    const bool moods = !mood_cells_.empty() && mood_side_ == width && mood_side_ == height &&
                       mood_codes_.size() == mood_cells_.size();
    // P6-05a: at or above VECTOR_ZOOM the routes are drawn in screen space
    // and left out of the tiles.
    tiles_vector_ = routes_in_screen_space();
    const bool routes = !tiles_vector_ && !route_cells_.empty() && route_side_ == width && route_side_ == height &&
                        route_rgb_.size() == route_cells_.size() * 3U;
    if (moods || marks || routes) {
        composed_.assign(bytes, bytes + width * height * 3U);
    }
    if (moods) {
        for (std::size_t i = 0; i < mood_cells_.size(); ++i) {
            const std::size_t at = static_cast<std::size_t>(mood_cells_[i]) * 3U;
            if (at + 3U > composed_.size()) {
                continue;
            }
            const worldgen::inspect::Rgb out = mood_pixel(
                worldgen::inspect::Rgb{composed_[at], composed_[at + 1U], composed_[at + 2U]}, mood_codes_[i]);
            composed_[at] = out.r;
            composed_[at + 1U] = out.g;
            composed_[at + 2U] = out.b;
        }
        bytes = composed_.data();
    }
    if (marks) {
        for (std::size_t i = 0; i < mark_cells_.size(); ++i) {
            const std::size_t at = static_cast<std::size_t>(mark_cells_[i]) * 3U;
            if (at + 3U > composed_.size()) {
                continue;
            }
            // P6-06a 15.1: the library's pixel (fill or ring).
            const uint8_t* t = mark_tints_.data() + i * 4U;
            const worldgen::inspect::Rgb out = worldgen::inspect::land_mark_pixel(
                worldgen::inspect::Rgb{composed_[at], composed_[at + 1U], composed_[at + 2U]}, t[0], t[1] != 0U,
                t[2] != 0U);
            composed_[at] = out.r;
            composed_[at + 1U] = out.g;
            composed_[at + 2U] = out.b;
        }
        bytes = composed_.data();
    }
    if (routes) {
        for (std::size_t i = 0; i < route_cells_.size(); ++i) {
            const std::size_t at = static_cast<std::size_t>(route_cells_[i]) * 3U;
            if (at + 3U <= composed_.size()) {
                composed_[at] = route_rgb_[i * 3U];
                composed_[at + 1U] = route_rgb_[i * 3U + 1U];
                composed_[at + 2U] = route_rgb_[i * 3U + 2U];
            }
        }
        bytes = composed_.data();
    }
    // P6-05b: the smooth strips, when there is a smooth map for this image.
    const bool smooth = smooth_active();
    if (smooth) {
        compose_smooth();
    }
    const int64_t t_composed = usec();
    upload_times_.compose = t_composed - t_start;
    if (!changed_only || shown_.size() != width * height * 3U || smooth != smooth_tiles_ ||
        (smooth && smooth_shown_.size() != smooth_next_.size())) {
        tiles_.clear();
        shown_.assign(bytes, bytes + width * height * 3U);
        smooth_tiles_ = smooth;
        if (smooth) {
            smooth_shown_ = smooth_next_;
        } else {
            smooth_shown_.clear();
        }
        for (int32_t ty = 0; ty < image_size_.y; ty += TILE) {
            for (int32_t tx = 0; tx < image_size_.x; tx += TILE) {
                Tile tile;
                tile.rect = godot::Rect2i(tx, ty, std::min(TILE, image_size_.x - tx), std::min(TILE, image_size_.y - ty));
                tile.texture = godot::ImageTexture::create_from_image(tile_image(tile.rect));
                tiles_.push_back(std::move(tile));
            }
        }
        tiles_uploaded_ += static_cast<int64_t>(tiles_.size());
        upload_times_.whole = true;
        upload_times_.build = usec() - t_composed;
        return;
    }
    const auto row_at = [width](int32_t x, int32_t y) {
        return (static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x)) * 3U;
    };
    // Which tiles differ (the raster in the tile, the smooth strips in the
    // tile and its apron), then the new bytes, then those tiles' textures.
    std::vector<uint8_t> dirty(tiles_.size(), 0);
    for (std::size_t t = 0; t < tiles_.size(); ++t) {
        const Tile& tile = tiles_[t];
        const auto row_bytes = static_cast<std::size_t>(tile.rect.size.x) * 3U;
        const int32_t y_end = tile.rect.position.y + tile.rect.size.y;
        bool differs = false;
        for (int32_t y = tile.rect.position.y; y < y_end && !differs; ++y) {
            const std::size_t at = row_at(tile.rect.position.x, y);
            differs = std::memcmp(bytes + at, shown_.data() + at, row_bytes) != 0;
        }
        if (!differs && smooth) {
            const int32_t x0 = std::max(0, tile.rect.position.x - SMOOTH_APRON);
            const int32_t x1 = std::min(image_size_.x, tile.rect.position.x + tile.rect.size.x + SMOOTH_APRON);
            const int32_t y0 = std::max(0, tile.rect.position.y - SMOOTH_APRON);
            const int32_t y1 = std::min(image_size_.y, y_end + SMOOTH_APRON);
            for (int32_t y = y0; y < y1 && !differs; ++y) {
                const std::size_t at = (static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x0)) * 12U;
                differs = std::memcmp(smooth_next_.data() + at, smooth_shown_.data() + at,
                                      static_cast<std::size_t>(x1 - x0) * 12U) != 0;
            }
        }
        dirty[t] = differs ? 1U : 0U;
    }
    std::memcpy(shown_.data(), bytes, shown_.size());
    if (smooth) {
        smooth_shown_.swap(smooth_next_);
    }
    const int64_t t_dirty = usec();
    upload_times_.dirty = t_dirty - t_composed;
    for (std::size_t t = 0; t < tiles_.size(); ++t) {
        if (dirty[t] != 0U) {
            const int64_t b0 = usec();
            const godot::Ref<godot::Image> img = tile_image(tiles_[t].rect);
            const int64_t b1 = usec();
            tiles_[t].texture->update(img);
            upload_times_.build += b1 - b0;
            upload_times_.update += usec() - b1;
            ++tiles_uploaded_;
        }
    }
}

bool LayerMapView::smooth_active() const noexcept {
    return screen_space_routes_ && smooth_src_ && smooth_src_->valid() &&
           smooth_src_->width == static_cast<uint32_t>(image_size_.x) &&
           smooth_src_->height == static_cast<uint32_t>(image_size_.y);
}

void LayerMapView::compose_smooth() {
    // Per cell 12 bytes, strips 1 to 3 of the tile: the bare colour with
    // the land marks of the smooth view, the class; region and holder; group.
    const SmoothMap& m = *smooth_src_;
    const std::size_t n = std::size_t{m.width} * m.height;
    smooth_next_.resize(n * 12U);
    const bool territory = m.mode == SmoothMap::Mode::territory;
    uint8_t* o = smooth_next_.data();
    for (std::size_t i = 0; i < n; ++i, o += 12) {
        o[0] = m.rgb[i * 3U];
        o[1] = m.rgb[i * 3U + 1U];
        o[2] = m.rgb[i * 3U + 2U];
        o[3] = m.kind[i];
        o[4] = static_cast<uint8_t>(m.region[i] & 0xFFU);
        o[5] = static_cast<uint8_t>(m.region[i] >> 8U);
        const uint16_t holder = territory ? m.holder[i] : uint16_t{0};
        const uint16_t group = territory ? m.group[i] : uint16_t{0};
        o[6] = static_cast<uint8_t>(holder & 0xFFU);
        o[7] = static_cast<uint8_t>(holder >> 8U);
        o[8] = static_cast<uint8_t>(group & 0xFFU);
        o[9] = static_cast<uint8_t>(group >> 8U);
        o[10] = 0;
        o[11] = 255;
    }
    // P6-08a 18: the land moods in the colour strip, before the land marks.
    if (mood_side_ == m.width && mood_side_ == m.height && mood_codes_.size() == mood_cells_.size()) {
        for (std::size_t k = 0; k < mood_cells_.size(); ++k) {
            const std::size_t at = static_cast<std::size_t>(mood_cells_[k]) * 12U;
            if (at + 12U > smooth_next_.size()) {
                continue;
            }
            const worldgen::inspect::Rgb out = mood_pixel(
                worldgen::inspect::Rgb{smooth_next_[at], smooth_next_[at + 1U], smooth_next_[at + 2U]}, mood_codes_[k]);
            smooth_next_[at] = out.r;
            smooth_next_[at + 1U] = out.g;
            smooth_next_[at + 2U] = out.b;
        }
    }
    if (mark_side_ == m.width && mark_side_ == m.height && mark_smooth_.size() == mark_cells_.size() * 4U) {
        for (std::size_t k = 0; k < mark_cells_.size(); ++k) {
            const std::size_t at = static_cast<std::size_t>(mark_cells_[k]) * 12U;
            const uint32_t a = mark_smooth_[k * 4U + 3U];
            if (a == 0U || at + 12U > smooth_next_.size()) {
                continue;
            }
            for (std::size_t c = 0; c < 3; ++c) {
                smooth_next_[at + c] = static_cast<uint8_t>(
                    (uint32_t{smooth_next_[at + c]} * (255U - a) + uint32_t{mark_smooth_[k * 4U + c]} * a + 127U) / 255U);
            }
        }
    }
}

void LayerMapView::set_smooth_map(std::shared_ptr<const SmoothMap> map) {
    smooth_src_ = std::move(map);
}

void LayerMapView::set_river_strokes(const std::vector<RiverStroke>& strokes) {
    rivers_ = strokes;
    queue_redraw();
}

godot::Ref<godot::Image> LayerMapView::get_smooth_image() const {
    const std::size_t n = static_cast<std::size_t>(image_size_.x) * static_cast<std::size_t>(image_size_.y);
    if (!smooth_tiles_ || n == 0 || smooth_shown_.size() != n * 12U) {
        return {};
    }
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(n * 3U));
    uint8_t* out = data.ptrw();
    for (std::size_t i = 0; i < n; ++i) {
        std::memcpy(out + i * 3U, smooth_shown_.data() + i * 12U, 3U);
    }
    return godot::Image::create_from_data(image_size_.x, image_size_.y, false, godot::Image::FORMAT_RGB8, data);
}

godot::Dictionary LayerMapView::get_smooth_state() const {
    godot::Dictionary d;
    d["smooth_tiles"] = smooth_tiles_;
    // As _draw sets them at the current zoom (the last drawn values may be
    // a frame old).
    d["vector_on"] = smooth_tiles_ && zoom_ >= VECTOR_ZOOM;
    d["smooth_t"] = smooth_tiles_ ? std::clamp((zoom_ - VECTOR_ZOOM) / VECTOR_ZOOM, 0.0, 1.0) : 0.0;
    d["drawn_vector_on"] = last_vector_on_;
    d["zoom"] = zoom_;
    return d;
}

LayerMapView::~LayerMapView() {
    if (tiles_ci_.is_valid() && godot::RenderingServer::get_singleton() != nullptr) {
        godot::RenderingServer::get_singleton()->free_rid(tiles_ci_);
    }
}

void LayerMapView::ensure_tiles_item() {
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    if (!tiles_ci_.is_valid()) {
        tiles_ci_ = rs->canvas_item_create();
        rs->canvas_item_set_parent(tiles_ci_, get_canvas_item());
        rs->canvas_item_set_draw_behind_parent(tiles_ci_, true);
        rs->canvas_item_set_default_texture_filter(tiles_ci_, godot::RenderingServer::CANVAS_ITEM_TEXTURE_FILTER_NEAREST);
    }
    if (smooth_material_.is_null()) {
        godot::Ref<godot::Shader> shader;
        shader.instantiate();
        shader->set_code(SMOOTH_SHADER);
        smooth_material_.instantiate();
        smooth_material_->set_shader(shader);
    }
}

void LayerMapView::draw_tiles() {
    // The tiles on their own canvas item, behind this control's drawing, so
    // that the smooth map's shader applies to them only (P6-05b).
    ensure_tiles_item();
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    rs->canvas_item_clear(tiles_ci_);
    if (tiles_.empty()) {
        return;
    }
    const auto z = static_cast<float>(zoom_);
    if (smooth_tiles_) {
        const bool vector_on = zoom_ >= VECTOR_ZOOM;
        const auto t = static_cast<float>(std::clamp((zoom_ - VECTOR_ZOOM) / VECTOR_ZOOM, 0.0, 1.0));
        rs->canvas_item_set_material(tiles_ci_, smooth_material_->get_rid());
        smooth_material_->set_shader_parameter("zoom", z);
        smooth_material_->set_shader_parameter("vector_on", vector_on);
        smooth_material_->set_shader_parameter("smooth_t", t);
        smooth_material_->set_shader_parameter("mode", static_cast<int64_t>(smooth_src_ ? static_cast<int>(smooth_src_->mode) : 0));
        smooth_material_->set_shader_parameter("realm_px", BORDER_REALM_PX);
        smooth_material_->set_shader_parameter("inner_px", BORDER_INNER_PX);
        last_vector_on_ = vector_on;
        last_smooth_t_ = t;
    } else {
        rs->canvas_item_set_material(tiles_ci_, godot::RID());
        last_vector_on_ = false;
        last_smooth_t_ = 0.0F;
    }
    const auto apron = static_cast<float>(SMOOTH_APRON);
    for (const Tile& tile : tiles_) {
        // Tile edges at offset + cell * zoom, so neighbours meet exactly.
        const godot::Vector2 from = offset_ + godot::Vector2(tile.rect.position) * z;
        const godot::Vector2 to = offset_ + godot::Vector2(tile.rect.position + tile.rect.size) * z;
        if (smooth_tiles_) {
            rs->canvas_item_add_texture_rect_region(tiles_ci_, godot::Rect2(from, to - from), tile.texture->get_rid(),
                                                    godot::Rect2(apron, apron, static_cast<float>(tile.rect.size.x),
                                                                 static_cast<float>(tile.rect.size.y)),
                                                    godot::Color(1, 1, 1, 1), false, false);  // no UV clip: the apron holds the neighbours
        } else {
            rs->canvas_item_add_texture_rect(tiles_ci_, godot::Rect2(from, to - from), tile.texture->get_rid());
        }
    }
}

godot::Ref<godot::Image> LayerMapView::tile_image(const godot::Rect2i& rect) const {
    // The RGBA8 pixels of a tile, from the bytes shown (RGB8).
    const auto width = static_cast<std::size_t>(image_size_.x);
    if (smooth_tiles_) {
        // P6-05b: four strips with an apron; cells past the map's edge
        // repeat its edge.
        const int32_t sx = rect.size.x + 2 * SMOOTH_APRON;
        const int32_t sy = rect.size.y + 2 * SMOOTH_APRON;
        godot::PackedByteArray data;
        data.resize(static_cast<int64_t>(sx) * 4 * sy * 4);
        uint8_t* out = data.ptrw();
        const auto row = static_cast<std::size_t>(sx) * 4U * 4U;
        for (int32_t y = 0; y < sy; ++y) {
            const auto cy = static_cast<std::size_t>(std::clamp(rect.position.y - SMOOTH_APRON + y, 0, image_size_.y - 1));
            uint8_t* line = out + static_cast<std::size_t>(y) * row;
            for (int32_t x = 0; x < sx; ++x) {
                const auto cx = static_cast<std::size_t>(std::clamp(rect.position.x - SMOOTH_APRON + x, 0, image_size_.x - 1));
                const std::size_t cell = cy * width + cx;
                uint8_t* p0 = line + static_cast<std::size_t>(x) * 4U;
                const uint8_t* raster = shown_.data() + cell * 3U;
                p0[0] = raster[0];
                p0[1] = raster[1];
                p0[2] = raster[2];
                p0[3] = 255;
                const uint8_t* extra = smooth_shown_.data() + cell * 12U;
                for (std::size_t k = 1; k < 4; ++k) {
                    std::memcpy(p0 + k * static_cast<std::size_t>(sx) * 4U, extra + (k - 1U) * 4U, 4U);
                }
            }
        }
        return godot::Image::create_from_data(sx * 4, sy, false, godot::Image::FORMAT_RGBA8, data);
    }
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(rect.size.x) * rect.size.y * 4);
    uint8_t* out = data.ptrw();
    for (int32_t y = 0; y < rect.size.y; ++y) {
        const uint8_t* in = shown_.data() + (static_cast<std::size_t>(rect.position.y + y) * width +
                                             static_cast<std::size_t>(rect.position.x)) *
                                                3U;
        for (int32_t x = 0; x < rect.size.x; ++x) {
            out[0] = in[0];
            out[1] = in[1];
            out[2] = in[2];
            out[3] = 255;
            out += 4;
            in += 3;
        }
    }
    return godot::Image::create_from_data(rect.size.x, rect.size.y, false, godot::Image::FORMAT_RGBA8, data);
}

godot::Ref<godot::Image> LayerMapView::get_image() const {
    return image_;
}

godot::Ref<godot::Image> LayerMapView::get_tiles_image() const {
    if (image_.is_null() || shown_.size() != static_cast<std::size_t>(image_size_.x) * static_cast<std::size_t>(image_size_.y) * 3U) {
        return {};
    }
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(shown_.size()));
    std::memcpy(data.ptrw(), shown_.data(), shown_.size());
    return godot::Image::create_from_data(image_size_.x, image_size_.y, false, godot::Image::FORMAT_RGB8, data);
}

godot::Ref<godot::Image> LayerMapView::get_shown_image() const {
    if (image_.is_null() || shown_.size() != static_cast<std::size_t>(image_size_.x) * static_cast<std::size_t>(image_size_.y) * 3U) {
        return {};
    }
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(shown_.size()));
    uint8_t* out = data.ptrw();
    std::memcpy(out, shown_.data(), shown_.size());
    // P6-05a: the raster with the overlay whatever the zoom, as worldgen
    // draws it (the tiles leave the overlay out at or above VECTOR_ZOOM).
    if (tiles_vector_ && route_side_ == static_cast<uint32_t>(image_size_.x) &&
        route_side_ == static_cast<uint32_t>(image_size_.y) && route_rgb_.size() == route_cells_.size() * 3U) {
        for (std::size_t i = 0; i < route_cells_.size(); ++i) {
            const std::size_t at = static_cast<std::size_t>(route_cells_[i]) * 3U;
            if (at + 3U <= shown_.size()) {
                std::memcpy(out + at, route_rgb_.data() + i * 3U, 3U);
            }
        }
    }
    return godot::Image::create_from_data(image_size_.x, image_size_.y, false, godot::Image::FORMAT_RGB8, data);
}

void LayerMapView::set_matter_rings(const godot::Array& rings) {
    std::vector<MatterRing> next;
    next.reserve(static_cast<std::size_t>(rings.size()));
    for (int64_t i = 0; i < rings.size(); ++i) {
        const godot::Dictionary r = rings[i];
        next.push_back(MatterRing{r.get("x", int64_t{-1}), r.get("y", int64_t{-1}), r.get("radius", int64_t{1})});
    }
    const bool same = next.size() == matter_rings_.size() &&
                      std::equal(next.begin(), next.end(), matter_rings_.begin(), [](const MatterRing& a, const MatterRing& b) {
                          return a.x == b.x && a.y == b.y && a.radius == b.radius;
                      });
    if (!same) {
        matter_rings_ = std::move(next);
        queue_redraw();
    }
}

std::vector<LayerMapView::MatterRingDrawItem> LayerMapView::matter_ring_draw_items() const {
    std::vector<MatterRingDrawItem> out;
    const auto z = static_cast<float>(zoom_);
    for (const MatterRing& r : matter_rings_) {
        if (r.x < 0 || r.y < 0 || r.x >= image_size_.x || r.y >= image_size_.y || r.radius < 1) {
            continue;
        }
        const godot::Vector2 c = offset_ + godot::Vector2((static_cast<float>(r.x) + 0.5F) * z,
                                                         (static_cast<float>(r.y) + 0.5F) * z);
        const float half = std::max(static_cast<float>(r.radius) * z, static_cast<float>(r.radius) * MATTER_RING_MIN_PX);
        MatterRingDrawItem item;
        item.x = r.x;
        item.y = r.y;
        item.radius = r.radius;
        item.rect = godot::Rect2(c - godot::Vector2(half, half), godot::Vector2(2.0F * half, 2.0F * half));
        item.width = std::max(z, 2.0F);
        out.push_back(item);
    }
    return out;
}

void LayerMapView::set_matter_rumours(const godot::Array& marks) {
    std::vector<MatterRing> next;
    next.reserve(static_cast<std::size_t>(marks.size()));
    for (int64_t i = 0; i < marks.size(); ++i) {
        const godot::Dictionary r = marks[i];
        next.push_back(MatterRing{r.get("x", int64_t{-1}), r.get("y", int64_t{-1}), 0});
    }
    const bool same = next.size() == matter_rumours_.size() &&
                      std::equal(next.begin(), next.end(), matter_rumours_.begin(),
                                 [](const MatterRing& a, const MatterRing& b) { return a.x == b.x && a.y == b.y; });
    if (!same) {
        matter_rumours_ = std::move(next);
        queue_redraw();
    }
}

std::vector<LayerMapView::MatterRumourDrawItem> LayerMapView::matter_rumour_draw_items() const {
    std::vector<MatterRumourDrawItem> out;
    const auto z = static_cast<float>(zoom_);
    for (const MatterRing& r : matter_rumours_) {
        if (r.x < 0 || r.y < 0 || r.x >= image_size_.x || r.y >= image_size_.y) {
            continue;
        }
        MatterRumourDrawItem item;
        item.x = r.x;
        item.y = r.y;
        item.centre = offset_ + godot::Vector2((static_cast<float>(r.x) + 0.5F) * z, (static_cast<float>(r.y) + 0.5F) * z);
        item.radius = std::max(1.5F * z, MATTER_RUMOUR_MIN_PX);
        item.width = std::max(0.5F * z, 1.5F);
        out.push_back(item);
    }
    return out;
}

void LayerMapView::set_plan_veil_shown(bool shown) {
    if (shown != plan_veil_shown_) {
        plan_veil_shown_ = shown;
        queue_redraw();
    }
}

void LayerMapView::set_plan_shapes(std::shared_ptr<const std::vector<PlanShape>> shapes, bool shown) {
    if (shapes == plan_shapes_ && shown == plans_shown_) {
        return;
    }
    plan_shapes_ = std::move(shapes);
    plans_shown_ = shown;
    queue_redraw();
}

void LayerMapView::set_route_strokes(const std::vector<RouteStroke>& strokes) {
    const bool same = strokes.size() == route_strokes_.size() &&
                      std::equal(strokes.begin(), strokes.end(), route_strokes_.begin(),
                                 [](const RouteStroke& a, const RouteStroke& b) {
                                     return a.style == b.style && a.geometry == b.geometry;
                                 });
    if (same) {
        return;
    }
    route_strokes_ = strokes;
    sync_route_mode();
    queue_redraw();
}

void LayerMapView::set_screen_space_routes(bool on) {
    screen_space_routes_ = on;
    if (image_.is_valid() && !tiles_.empty() && (routes_in_screen_space() != tiles_vector_ || smooth_active() != smooth_tiles_)) {
        upload_tiles(true);  // P6-05b: the smooth layout follows the option too
    }
    queue_redraw();
}

void LayerMapView::sync_route_mode() {
    if (image_.is_valid() && !tiles_.empty() && routes_in_screen_space() != tiles_vector_) {
        upload_tiles(true);
    }
}

void LayerMapView::set_route_overlay(const std::vector<uint32_t>& cells, const std::vector<uint8_t>& rgb,
                                     uint32_t side) {
    if (cells == route_cells_ && rgb == route_rgb_ && side == route_side_) {
        return;
    }
    route_cells_ = cells;
    route_rgb_ = rgb;
    route_side_ = side;
    if (image_.is_valid() && !tiles_.empty()) {
        upload_tiles(true);
        queue_redraw();
    }
}

void LayerMapView::set_mood_overlay(const std::vector<uint32_t>& cells, const std::vector<uint8_t>& codes,
                                    uint32_t side) {
    if (cells == mood_cells_ && codes == mood_codes_ && side == mood_side_) {
        return;
    }
    mood_cells_ = cells;
    mood_codes_ = codes;
    mood_side_ = side;
    if (image_.is_valid() && !tiles_.empty()) {
        upload_tiles(true);
        queue_redraw();
    }
}

void LayerMapView::set_mark_overlay(const std::vector<uint32_t>& cells, const std::vector<uint8_t>& tints,
                                    uint32_t side, const std::vector<MarkRing>& rings,
                                    const std::vector<uint32_t>& slots) {
    const bool same_rings = rings.size() == mark_rings_.size() &&
                            std::equal(rings.begin(), rings.end(), mark_rings_.begin(), [](const MarkRing& a, const MarkRing& b) {
                                return a.x == b.x && a.y == b.y && a.radius == b.radius && a.kind == b.kind && a.old == b.old;
                            });
    if (cells == mark_cells_ && tints == mark_tints_ && side == mark_side_ && same_rings) {
        return;
    }
    mark_cells_ = cells;
    mark_tints_ = tints;
    mark_side_ = side;
    mark_rings_ = rings;
    mark_slot_at_.assign(slots.size() == cells.size() ? std::size_t{side} * side : 0U, UINT32_MAX);
    for (std::size_t i = 0; i < slots.size() && i < cells.size(); ++i) {
        if (cells[i] < mark_slot_at_.size()) {
            mark_slot_at_[cells[i]] = slots[i];
        }
    }
    mark_smooth_ = smooth_mark_tints(mark_cells_, mark_tints_, mark_side_);  // P6-05b
    if (image_.is_valid() && !tiles_.empty()) {
        upload_tiles(true);
        queue_redraw();
    }
}

void LayerMapView::clear_image() {
    image_.unref();
    tiles_.clear();
    shown_.clear();
    smooth_shown_.clear();
    smooth_tiles_ = false;
    mask_tiles_.clear();
    mask_shown_.clear();
    mask_size_ = godot::Vector2i();
    gold_frames_.clear();
    place_frame_ = -1;
    event_place_ = godot::Vector2i(-1, -1);
    image_size_ = godot::Vector2i();
    hovered_ = godot::Vector2i(-1, -1);
    queue_redraw();
}

void LayerMapView::fit_to_view() {
    // Stays fitted through later resizes (the first layout passes give
    // temporary sizes) until the user pans or zooms.
    stop_zoom_animation();
    auto_fit_ = true;
    apply_fit();
}

void LayerMapView::apply_fit() {
    const godot::Vector2 view = get_size();
    if (image_size_.x <= 0 || image_size_.y <= 0 || view.x <= 0.0F || view.y <= 0.0F) {
        return;
    }
    const double zx = static_cast<double>(view.x) / static_cast<double>(image_size_.x);
    const double zy = static_cast<double>(view.y) / static_cast<double>(image_size_.y);
    zoom_ = std::clamp(std::min(zx, zy), MIN_ZOOM, MAX_ZOOM);
    const godot::Vector2 shown = godot::Vector2(image_size_) * static_cast<float>(zoom_);
    offset_ = (view - shown) * 0.5F;
    sync_route_mode();
    queue_redraw();
}

godot::Rect2 LayerMapView::get_shown_rect() const {
    if (tiles_.empty()) {
        return {};
    }
    return {offset_, godot::Vector2(image_size_) * static_cast<float>(zoom_)};
}

void LayerMapView::set_zoom(double zoom) {
    stop_zoom_animation();
    zoom_about(get_size() * 0.5F, zoom / zoom_);
}

void LayerMapView::stop_zoom_animation() {
    if (zoom_animating_) {
        zoom_animating_ = false;
        set_process_internal(false);
    }
}

double LayerMapView::get_zoom() const {
    return zoom_;
}

void LayerMapView::zoom_about(godot::Vector2 anchor, double factor) {
    auto_fit_ = false;
    const double zoom = std::clamp(zoom_ * factor, MIN_ZOOM, MAX_ZOOM);
    const auto applied = static_cast<float>(zoom / zoom_);
    offset_ = anchor - (anchor - offset_) * applied;
    zoom_ = zoom;
    sync_route_mode();
    queue_redraw();
    if (mouse_inside_) {  // P6-05 15.1: the glyph under the mouse may change form
        update_hover(mouse_position_);
    }
}

void LayerMapView::centre_on(godot::Vector2 cell, double zoom) {
    stop_zoom_animation();
    auto_fit_ = false;
    zoom_ = std::clamp(zoom, MIN_ZOOM, MAX_ZOOM);
    offset_ = get_size() * 0.5F - (cell + godot::Vector2(0.5F, 0.5F)) * static_cast<float>(zoom_);
    sync_route_mode();
    queue_redraw();
    if (mouse_inside_) {
        update_hover(mouse_position_);
    }
}

godot::Vector2 LayerMapView::cell_centre_position(int64_t x, int64_t y) const {
    return {static_cast<float>(static_cast<double>(offset_.x) + (static_cast<double>(x) + 0.5) * zoom_),
            static_cast<float>(static_cast<double>(offset_.y) + (static_cast<double>(y) + 0.5) * zoom_)};
}

godot::Vector2i LayerMapView::cell_at(godot::Vector2 position) const {
    if (tiles_.empty()) {
        return {-1, -1};
    }
    const godot::Vector2 local = (position - offset_) / static_cast<float>(zoom_);
    const auto x = static_cast<int32_t>(std::floor(local.x));
    const auto y = static_cast<int32_t>(std::floor(local.y));
    if (x < 0 || y < 0 || x >= image_size_.x || y >= image_size_.y) {
        return {-1, -1};
    }
    return {x, y};
}

void LayerMapView::update_hover(godot::Vector2 position) {
    mouse_position_ = position;
    mouse_inside_ = true;
    const godot::Vector2i cell = cell_at(position);
    if (cell != hovered_) {
        hovered_ = cell;
        emit_signal("cell_hovered", cell.x, cell.y);
    }
    update_marker_hover();
}

void LayerMapView::update_marker_hover() {
    const int64_t hit = mouse_inside_ ? marker_at(mouse_position_) : -1;
    if (hit != hovered_marker_) {
        hovered_marker_ = hit;
        emit_signal("marker_hovered", hit);
    }
}

void LayerMapView::_draw() {
    if (tiles_.empty()) {
        if (tiles_ci_.is_valid()) {
            godot::RenderingServer::get_singleton()->canvas_item_clear(tiles_ci_);
        }
        return;
    }
    const auto z = static_cast<float>(zoom_);
    draw_tiles();
    // P6-05b: the rivers as lines, then (P6-05a) the routes in screen space,
    // under the mask and the glyphs.
    for (const RouteDrawItem& item : river_draw_items()) {
        godot::PackedVector2Array points;
        points.resize(static_cast<int64_t>(item.points.size()));
        std::copy(item.points.begin(), item.points.end(), points.ptrw());
        draw_polyline(points, item.colour, item.width, true);
    }
    draw_plan_rivers();  // P6-08b L-B12: the plans' own river bands, with the map's rivers
    // P6-06a 15.1: the land marks' edge rings in the smooth map, under the
    // routes.
    for (const MarkRingDrawItem& item : mark_ring_draw_items()) {
        godot::PackedVector2Array points;
        godot::PackedColorArray colours;
        points.resize(static_cast<int64_t>(item.points.size()));
        colours.resize(static_cast<int64_t>(item.colours.size()));
        std::copy(item.points.begin(), item.points.end(), points.ptrw());
        std::copy(item.colours.begin(), item.colours.end(), colours.ptrw());
        draw_polyline_colors(points, colours, item.width, false);
    }
    for (const RouteDrawItem& item : route_draw_items()) {
        godot::PackedVector2Array points;
        points.resize(static_cast<int64_t>(item.points.size()));
        std::copy(item.points.begin(), item.points.end(), points.ptrw());
        if (item.segments) {
            draw_multiline(points, item.colour, item.width, true);
        } else {
            draw_polyline(points, item.colour, item.width, true);
        }
    }
    draw_plans();  // P6-08 22: above land marks and routes, below the mask and the markers
    // P4-05 6.2 item 1: the dimming mask, when it fits the image.
    if (mask_size_ == image_size_) {
        for (const Tile& tile : mask_tiles_) {
            const godot::Vector2 from = offset_ + godot::Vector2(tile.rect.position) * z;
            const godot::Vector2 to = offset_ + godot::Vector2(tile.rect.position + tile.rect.size) * z;
            draw_texture_rect(tile.texture, godot::Rect2(from, to - from), false);
        }
    }
    const int32_t g = glyph_cell_size();
    const int32_t half = g / 2;
    if (!markers_.empty()) {
        const auto start = static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec());
        // Towers last, above every other entry (P5-04a: a tower in the wild
        // one cell from a town was hidden under the town's glyph); the
        // tower glyph is narrow, so the town stays visible around it.
        for (int layer = 0; layer < DRAW_LAYERS; ++layer) {
        for (const Marker& marker : markers_) {
            if (!marker_drawn(marker) || on_top(marker) != layer) {
                continue;
            }
            const godot::Ref<godot::ImageTexture> texture = glyph_texture(marker, g);
            if (texture.is_null()) {
                continue;
            }
            const godot::Vector2i c = marker_centre(marker);
            const int32_t r = marker.cells->radius;
            draw_texture(texture, godot::Vector2(static_cast<float>(c.x - r * g - half),
                                                 static_cast<float>(c.y - r * g - half)));
        }
        }
        // P6-05 16: the count beside each group glyph drawn.
        const godot::Ref<godot::Font> font = get_theme_default_font();
        const int32_t font_size = get_theme_default_font_size();
        for (const auto& [index, label] : group_labels()) {
            const Marker& marker = markers_[static_cast<std::size_t>(index)];
            const godot::Vector2i c = marker_centre(marker);
            const int32_t r = marker.cells->radius;
            if (font.is_valid()) {
                const godot::Vector2 at(static_cast<float>(c.x + r * g + half + 2),
                                        static_cast<float>(c.y) + static_cast<float>(font_size) * 0.35F);
                draw_string_outline(font, at, godot::String(label.c_str()), godot::HORIZONTAL_ALIGNMENT_LEFT, -1.0F,
                                    font_size, 4, godot::Color(1, 1, 1));
                draw_string(font, at, godot::String(label.c_str()), godot::HORIZONTAL_ALIGNMENT_LEFT, -1.0F, font_size,
                            godot::Color(0, 0, 0));
            }
        }
        last_marker_draw_usec_ = static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec()) - start;
        ++marker_draws_;
    }
    // P6-09b 18: the great matter's rings, above every glyph.
    for (const MatterRingDrawItem& item : matter_ring_draw_items()) {
        draw_rect(item.rect, godot::Color(static_cast<float>(worldgen::inspect::MARKER_MATTER.r) / 255.0F,
                                          static_cast<float>(worldgen::inspect::MARKER_MATTER.g) / 255.0F,
                                          static_cast<float>(worldgen::inspect::MARKER_MATTER.b) / 255.0F),
                  false, item.width);
    }
    // P6-09e 19: where the great matter is heard of, a paler circle.
    for (const MatterRumourDrawItem& item : matter_rumour_draw_items()) {
        draw_arc(item.centre, item.radius, 0.0F, 6.2831853F, 32, godot::Color(1.0F, 0.78F, 0.95F), item.width, true);
    }
    // 6.2 item 3: frames; item 4: the event place.
    for (const int64_t index : gold_frames_) {
        draw_marker_frame(index, FRAME_GOLD);
    }
    if (place_frame_ >= 0) {
        draw_marker_frame(place_frame_, FRAME_PLACE);
    }
    if (event_place_.x >= 0 && event_place_.y >= 0 && event_place_.x < image_size_.x && event_place_.y < image_size_.y) {
        const double cx = std::floor(static_cast<double>(offset_.x) + (static_cast<double>(event_place_.x) + 0.5) * zoom_);
        const double cy = std::floor(static_cast<double>(offset_.y) + (static_cast<double>(event_place_.y) + 0.5) * zoom_);
        const auto r = static_cast<float>(EVENT_PLACE_HALF * g);
        const godot::Vector2 c(static_cast<float>(cx), static_cast<float>(cy));
        // A 2 px line centred on the square's edge: white at half-size r,
        // black just outside it.
        draw_rect(godot::Rect2(c - godot::Vector2(r, r), godot::Vector2(2.0F * r, 2.0F * r)), godot::Color(1, 1, 1),
                  false, 2.0F);
        draw_rect(godot::Rect2(c - godot::Vector2(r + 2.0F, r + 2.0F), godot::Vector2(2.0F * r + 4.0F, 2.0F * r + 4.0F)),
                  godot::Color(0, 0, 0), false, 2.0F);
    }
    // P4-06 7: the flashes, last.
    for (const FlashRing& f : flashes_) {
        if (f.x < 0 || f.y < 0 || f.x >= image_size_.x || f.y >= image_size_.y || f.life <= 0) {
            continue;
        }
        const double t = std::clamp(static_cast<double>(f.age) / static_cast<double>(f.life), 0.0, 1.0);
        const double cx = std::floor(static_cast<double>(offset_.x) + (static_cast<double>(f.x) + 0.5) * zoom_);
        const double cy = std::floor(static_cast<double>(offset_.y) + (static_cast<double>(f.y) + 0.5) * zoom_);
        const double radius = (6.0 + 14.0 * t) * static_cast<double>(g);
        godot::Color colour(static_cast<float>((f.colour >> 16) & 0xFF) / 255.0F,
                            static_cast<float>((f.colour >> 8) & 0xFF) / 255.0F,
                            static_cast<float>(f.colour & 0xFF) / 255.0F, static_cast<float>(1.0 - t));
        draw_arc(godot::Vector2(static_cast<float>(cx), static_cast<float>(cy)), static_cast<float>(radius), 0.0F,
                 6.2831853F, 48, colour, static_cast<float>(2 * g), true);
    }
}

void LayerMapView::set_flashes(const godot::Array& flashes) {
    if (flashes_.empty() && flashes.is_empty()) {
        return;
    }
    flashes_.clear();
    flashes_.reserve(static_cast<std::size_t>(flashes.size()));
    for (int64_t i = 0; i < flashes.size(); ++i) {
        const godot::Dictionary f = flashes[i];
        flashes_.push_back(FlashRing{f.get("x", int64_t{-1}), f.get("y", int64_t{-1}),
                                     f.get("colour", int64_t{0xFFFFFF}), f.get("age", int64_t{0}),
                                     f.get("life", int64_t{1})});
    }
    queue_redraw();
}

void LayerMapView::draw_marker_frame(int64_t index, godot::Color colour) {
    if (index < 0 || static_cast<std::size_t>(index) >= markers_.size()) {
        return;
    }
    const Marker& marker = markers_[static_cast<std::size_t>(index)];
    if (!marker_drawn(marker)) {
        return;
    }
    const int32_t g = glyph_cell_size();
    const int32_t half = g / 2;
    const godot::Vector2i c = marker_centre(marker);
    const int32_t r = marker.cells->radius;
    // The glyph covers [c - r g - half, c - r g - half + (2r + 1) g); the
    // frame is a 2 px line just outside it.
    const auto x0 = static_cast<float>(c.x - r * g - half);
    const auto y0 = static_cast<float>(c.y - r * g - half);
    const auto side = static_cast<float>((2 * r + 1) * g);
    draw_rect(godot::Rect2(x0 - 1.0F, y0 - 1.0F, side + 2.0F, side + 2.0F), colour, false, 2.0F);
}

// --- Routes in screen space (P6-05a) -------------------------------------------

namespace {

godot::Color colour_of(worldgen::inspect::Rgb c) {
    return {static_cast<float>(c.r) / 255.0F, static_cast<float>(c.g) / 255.0F, static_cast<float>(c.b) / 255.0F};
}

// A stroke's points on screen, with each point's water flag: points closer
// than one pixel to the last one kept are dropped (the last point and a
// change of the flag are always kept).
void to_screen_points(const RouteGeometry& g, godot::Vector2 offset, float z, std::vector<godot::Vector2>& points,
                      std::vector<uint8_t>& wet) {
    points.clear();
    wet.clear();
    const std::size_t n = g.x.size();
    for (std::size_t i = 0; i < n; ++i) {
        const godot::Vector2 p(offset.x + g.x[i] * z, offset.y + g.y[i] * z);
        const bool keep = points.empty() || i + 1 == n || g.wet[i] != wet.back() ||
                          (p - points.back()).length_squared() >= 1.0F;
        if (keep) {
            points.push_back(p);
            wet.push_back(g.wet[i]);
        }
    }
}

// P6-05b: one more pass of Chaikin's corner cutting on screen points (the
// ends kept), so that a line stays a curve when one cell spans many pixels.
void refine(std::vector<godot::Vector2>& points, std::vector<uint8_t>& wet) {
    const std::size_t n = points.size();
    if (n < 3) {
        return;
    }
    std::vector<godot::Vector2> p;
    std::vector<uint8_t> w;
    p.reserve(2 * n);
    w.reserve(2 * n);
    p.push_back(points.front());
    w.push_back(wet.front());
    for (std::size_t i = 0; i + 1 < n; ++i) {
        if (i > 0) {
            p.push_back(points[i] * 0.75F + points[i + 1] * 0.25F);
            w.push_back(wet[i]);
        }
        if (i + 2 < n) {
            p.push_back(points[i] * 0.25F + points[i + 1] * 0.75F);
            w.push_back(wet[i + 1]);
        }
    }
    p.push_back(points.back());
    w.push_back(wet.back());
    points.swap(p);
    wet.swap(w);
}

// The points of to_screen_points, with one (two) more passes of corner
// cutting above zoom 16 (64) (P6-05b).
void to_screen(const RouteGeometry& g, godot::Vector2 offset, float z, std::vector<godot::Vector2>& points,
               std::vector<uint8_t>& wet) {
    to_screen_points(g, offset, z, points, wet);
    for (int pass = z > 64.0F ? 2 : z > 16.0F ? 1 : 0; pass > 0; --pass) {
        refine(points, wet);
    }
}

// The dashes of a line as pairs of points: on, off lengths along it,
// starting with a dash; with solid_wet, every segment between two water
// points is drawn whole.
void dashes(const std::vector<godot::Vector2>& points, const std::vector<uint8_t>& wet, float on, float off,
            bool solid_wet, std::vector<godot::Vector2>& out) {
    const float period = on + off;
    float phase = 0.0F;
    for (std::size_t i = 0; i + 1 < points.size(); ++i) {
        const godot::Vector2 a = points[i];
        const godot::Vector2 b = points[i + 1];
        const float length = (b - a).length();
        if (length <= 0.0F) {
            continue;
        }
        if (solid_wet && wet[i] != 0U && wet[i + 1] != 0U) {
            out.push_back(a);
            out.push_back(b);
            phase = std::fmod(phase + length, period);
            continue;
        }
        float t = 0.0F;
        while (t < length) {
            const bool in_dash = phase < on;
            const float step = std::min(in_dash ? on - phase : period - phase, length - t);
            if (in_dash) {
                out.push_back(a + (b - a) * (t / length));
                out.push_back(a + (b - a) * ((t + step) / length));
            }
            t += step;
            phase += step;
            if (phase >= period) {
                phase -= period;
            }
        }
    }
}

// The pieces of a polyline between distances (from, to) along it, as pairs
// of points; a piece over several segments is several pairs that share
// their joining points exactly.
void spans_of(const std::vector<godot::Vector2>& points, const std::vector<std::pair<float, float>>& spans,
              std::vector<godot::Vector2>& out) {
    if (points.size() < 2 || spans.empty()) {
        return;
    }
    std::vector<float> at(points.size(), 0.0F);
    for (std::size_t i = 1; i < points.size(); ++i) {
        at[i] = at[i - 1] + (points[i] - points[i - 1]).length();
    }
    const auto point_at = [&](std::size_t seg, float d) {
        const float l = at[seg + 1] - at[seg];
        return l > 0.0F ? points[seg] + (points[seg + 1] - points[seg]) * ((d - at[seg]) / l) : points[seg];
    };
    for (const auto& [from, to] : spans) {
        for (std::size_t i = 0; i + 1 < points.size(); ++i) {
            const float a = std::max(from, at[i]);
            const float b = std::min(to, at[i + 1]);
            if (b > a) {
                out.push_back(a == at[i] ? points[i] : point_at(i, a));
                out.push_back(b == at[i + 1] ? points[i + 1] : point_at(i, b));
            }
        }
    }
}

float polyline_length(const std::vector<godot::Vector2>& points) {
    float l = 0.0F;
    for (std::size_t i = 1; i < points.size(); ++i) {
        l += (points[i] - points[i - 1]).length();
    }
    return l;
}

}  // namespace

std::vector<std::pair<float, float>> LayerMapView::ferry_dash_spans(float length, float zoom, float dash) {
    std::vector<std::pair<float, float>> out;
    const float u = length - zoom;
    const float s = zoom / 2.0F;
    if (!(u > 0.0F)) {
        return out;
    }
    if (u >= 3.0F * dash) {
        const auto k = static_cast<int>(std::floor((u + dash) / (2.0F * dash)));
        const float gap = (u - static_cast<float>(k) * dash) / static_cast<float>(k - 1);
        for (int j = 0; j < k; ++j) {
            const float from = s + static_cast<float>(j) * (dash + gap);
            out.emplace_back(from, from + dash);
        }
    } else if (u >= 4.0F) {
        out.emplace_back(s, s + u / 4.0F);
        out.emplace_back(s + 3.0F * u / 4.0F, s + u);
    } else {
        out.emplace_back(s, s + u);
    }
    return out;
}

LayerMapView::RouteWidths LayerMapView::route_widths(double zoom) noexcept {
    RouteWidths w;
    w.t = line_growth(zoom);
    w.core = 2.0F + 3.0F * w.t;
    w.casing = w.core + 2.0F * (1.25F + 0.75F * w.t);
    w.old_core = 0.75F * w.core;
    w.old_case = w.old_core + 2.0F * (1.0F + 0.25F * w.t);
    w.sea = 2.0F + 1.5F * w.t;
    w.trail = 2.0F + 1.5F * w.t;
    const float grow = 1.0F + w.t;
    w.dash_on = 8.0F * grow;
    w.dash_off = 4.0F * grow;
    return w;
}

void LayerMapView::draw_plans() {
    if (!plans_shown() || tiles_.empty()) {
        return;
    }
    const auto z = static_cast<float>(zoom_);
    const bool full = zoom_ >= PLAN_ZOOM;
    const godot::Vector2 size = get_size();
    const float vx0 = -offset_.x / z - 1.0F, vy0 = -offset_.y / z - 1.0F;
    const float vx1 = (size.x - offset_.x) / z + 1.0F, vy1 = (size.y - offset_.y) / z + 1.0F;
    godot::PackedVector2Array points;
    for (const PlanShape& s : *plan_shapes_) {
        if (s.kind == PlanShape::Kind::river || s.kind == PlanShape::Kind::box) {
            continue;  // drawn with the map's rivers (L-B12)
        }
        if (s.veil && !plan_veil_shown_) {
            continue;  // P6-08c 11: the Veil box
        }
        const std::size_t least = s.kind == PlanShape::Kind::mark ? 1U : 2U;
        if ((s.kind == PlanShape::Kind::outline) == full || s.x.size() < least || s.x1 < vx0 || s.x0 > vx1 ||
            s.y1 < vy0 || s.y0 > vy1) {
            continue;
        }
        points.resize(static_cast<int64_t>(s.x.size()));
        godot::Vector2* w = points.ptrw();
        for (std::size_t i = 0; i < s.x.size(); ++i) {
            w[i] = godot::Vector2(offset_.x + s.x[i] * z, offset_.y + s.y[i] * z);
        }
        godot::Color c = colour_of(s.colour);
        c.a = s.alpha;
        switch (s.kind) {
            case PlanShape::Kind::outline:
                points.push_back(points[0]);
                draw_polyline(points, c, 1.0F, false);
                break;
            case PlanShape::Kind::fill:
                if (s.x.size() >= 3) {
                    // a fan from the first point (spec 21: polygons by their triangles)
                    for (std::size_t i = 1; i + 1 < s.x.size(); ++i) {
                        const godot::Vector2 e1 = w[i] - w[0], e2 = w[i + 1] - w[0];
                        if (std::abs(e1.x * e2.y - e1.y * e2.x) < 0.01F) {
                            continue;  // a degenerate triangle
                        }
                        godot::PackedVector2Array tri;
                        tri.push_back(w[0]);
                        tri.push_back(w[i]);
                        tri.push_back(w[i + 1]);
                        godot::PackedColorArray cols;
                        cols.push_back(c);
                        draw_polygon(tri, cols);
                    }
                }
                break;
            case PlanShape::Kind::line:
                draw_polyline(points, c, plan_line_px(s, zoom_), true);
                break;
            case PlanShape::Kind::mark: {
                // P6-08b 8.5 (b): a cross of arms 6 screen pixels, lines 2 pixels wide.
                const godot::Vector2 m = w[0];
                const float a = 6.0F;
                draw_line(m + godot::Vector2(-a, -a), m + godot::Vector2(a, a), c, s.width_px, true);
                draw_line(m + godot::Vector2(-a, a), m + godot::Vector2(a, -a), c, s.width_px, true);
                break;
            }
            case PlanShape::Kind::river:
            case PlanShape::Kind::box:
                break;
        }
    }
}

std::vector<LayerMapView::RouteDrawItem> LayerMapView::route_draw_items() const {
    using worldgen::inspect::Rgb;
    std::vector<RouteDrawItem> out;
    if (!routes_in_screen_space() || tiles_.empty()) {
        return out;
    }
    const auto z = static_cast<float>(zoom_);
    const int32_t g = glyph_cell_size();
    const RouteWidths rw = route_widths(zoom_);
    const godot::Vector2 size = get_size();
    // The view in cells, widened by the widest stroke and a sea route's stub.
    const float margin =
        (rw.casing + static_cast<float>(worldgen::inspect::SITE_GLYPH_OFFSET * g)) / z + 1.0F;
    const float vx0 = -offset_.x / z - margin;
    const float vy0 = -offset_.y / z - margin;
    const float vx1 = (size.x - offset_.x) / z + margin;
    const float vy1 = (size.y - offset_.y) / z + margin;
    const auto visible = [&](const RouteGeometry& geo) {
        return !geo.x.empty() && geo.x1 >= vx0 && geo.x0 <= vx1 && geo.y1 >= vy0 && geo.y0 <= vy1;
    };
    const auto item = [](RouteStyle style, bool casing, bool segments, float width, Rgb colour) {
        RouteDrawItem i;
        i.style = style;
        i.casing = casing;
        i.segments = segments;
        i.width = width;
        i.colour = colour_of(colour);
        return i;
    };
    std::vector<godot::Vector2> points;
    std::vector<uint8_t> wet;
    // 1. Old roads: the case then the core, dashed on land, solid on water.
    {
        RouteDrawItem casing = item(RouteStyle::old_road, true, true, rw.old_case, worldgen::inspect::ROUTE_OLD_ROAD_EDGE);
        RouteDrawItem core = item(RouteStyle::old_road, false, true, rw.old_core, worldgen::inspect::ROUTE_OLD_ROAD);
        for (const RouteStroke& s : route_strokes_) {
            if (s.style == RouteStyle::old_road && s.geometry && visible(*s.geometry)) {
                to_screen(*s.geometry, offset_, z, points, wet);
                dashes(points, wet, rw.dash_on, rw.dash_off, true, core.points);
            }
        }
        casing.points = core.points;
        if (!core.points.empty()) {
            out.push_back(std::move(casing));
            out.push_back(std::move(core));
        }
        // P6-06a 15.3: an old ferry's crossing, the dashes of 15.2 in the
        // old road's widths and colours, as a pair of its own.
        RouteDrawItem old_casing =
            item(RouteStyle::old_ferry, true, true, rw.old_case, worldgen::inspect::ROUTE_OLD_ROAD_EDGE);
        RouteDrawItem old_core = item(RouteStyle::old_ferry, false, true, rw.old_core, worldgen::inspect::ROUTE_OLD_ROAD);
        for (const RouteStroke& s : route_strokes_) {
            if (s.style == RouteStyle::old_ferry && s.geometry && visible(*s.geometry)) {
                to_screen(*s.geometry, offset_, z, points, wet);
                spans_of(points, ferry_dash_spans(polyline_length(points), z, rw.dash_on), old_core.points);
            }
        }
        old_casing.points = old_core.points;
        if (!old_core.points.empty()) {
            out.push_back(std::move(old_casing));
            out.push_back(std::move(old_core));
        }
    }
    // 2. Sea routes: dashes, and from each end a solid stub down to the
    // harbour glyph (SITE_GLYPH_OFFSET glyph cells, as the glyph is placed).
    {
        RouteDrawItem dash = item(RouteStyle::sea, false, true, rw.sea, worldgen::inspect::ROUTE_SEA);
        RouteDrawItem stub = item(RouteStyle::sea_stub, false, true, rw.sea, worldgen::inspect::ROUTE_SEA);
        const auto down = static_cast<float>(worldgen::inspect::SITE_GLYPH_OFFSET * g);
        for (const RouteStroke& s : route_strokes_) {
            if (!s.geometry || !visible(*s.geometry)) {
                continue;
            }
            if (s.style == RouteStyle::sea) {
                to_screen(*s.geometry, offset_, z, points, wet);
                dashes(points, wet, rw.dash_on, rw.dash_off, false, dash.points);
            } else if (s.style == RouteStyle::sea_stub) {
                const godot::Vector2 p(offset_.x + s.geometry->x[0] * z, offset_.y + s.geometry->y[0] * z);
                stub.points.push_back(p);
                stub.points.push_back(p + godot::Vector2(0.0F, down));
            }
        }
        if (!dash.points.empty()) {
            out.push_back(std::move(dash));
        }
        if (!stub.points.empty()) {
            out.push_back(std::move(stub));
        }
    }
    // 3. Trails: dots.
    {
        RouteDrawItem dots = item(RouteStyle::trail, false, true, rw.trail, worldgen::inspect::ROUTE_TRAIL);
        for (const RouteStroke& s : route_strokes_) {
            if (s.style == RouteStyle::trail && s.geometry && visible(*s.geometry)) {
                to_screen(*s.geometry, offset_, z, points, wet);
                dashes(points, wet, rw.trail, 1.5F * rw.trail, false, dots.points);
            }
        }
        if (!dots.points.empty()) {
            out.push_back(std::move(dots));
        }
    }
    // 3a (P6-06a r2 15.2). Ferry crossings: cased road dashes fitted to the
    // crossing, every casing (ROUTE_BRIDGE_EDGE) before every core
    // (ROUTE_ROAD_CORE), in the road's widths, flat ends.
    {
        RouteDrawItem casing = item(RouteStyle::ferry, true, true, rw.casing, worldgen::inspect::ROUTE_BRIDGE_EDGE);
        RouteDrawItem core = item(RouteStyle::ferry, false, true, rw.core, worldgen::inspect::ROUTE_ROAD_CORE);
        for (const RouteStroke& s : route_strokes_) {
            if (s.style == RouteStyle::ferry && s.geometry && visible(*s.geometry)) {
                to_screen(*s.geometry, offset_, z, points, wet);
                spans_of(points, ferry_dash_spans(polyline_length(points), z, rw.dash_on), core.points);
            }
        }
        casing.points = core.points;
        if (!core.points.empty()) {
            out.push_back(std::move(casing));
            out.push_back(std::move(core));
        }
    }
    // 4, 5. Roads: every case (in the bridge colour where the road is over
    // water), then every core, so roads that meet or run together merge.
    {
        std::vector<RouteDrawItem> cores;
        for (const RouteStroke& s : route_strokes_) {
            if (s.style != RouteStyle::road || !s.geometry || !visible(*s.geometry)) {
                continue;
            }
            to_screen(*s.geometry, offset_, z, points, wet);
            if (points.size() < 2) {
                continue;
            }
            // The case in runs of one water flag (a segment is over water
            // when both its ends are).
            std::size_t start = 0;
            while (start + 1 < points.size()) {
                const bool bridge = wet[start] != 0U && wet[start + 1] != 0U;
                std::size_t end = start + 1;
                while (end + 1 < points.size() && (wet[end] != 0U && wet[end + 1] != 0U) == bridge) {
                    ++end;
                }
                RouteDrawItem run = item(RouteStyle::road, true, false, rw.casing,
                                         bridge ? worldgen::inspect::ROUTE_BRIDGE_EDGE : worldgen::inspect::ROUTE_ROAD_EDGE);
                run.points.assign(points.begin() + static_cast<std::ptrdiff_t>(start),
                                  points.begin() + static_cast<std::ptrdiff_t>(end) + 1);
                out.push_back(std::move(run));
                start = end;
            }
            RouteDrawItem core = item(RouteStyle::road, false, false, rw.core, worldgen::inspect::ROUTE_ROAD_CORE);
            core.points = points;
            cores.push_back(std::move(core));
        }
        for (RouteDrawItem& c : cores) {
            out.push_back(std::move(c));
        }
    }
    return out;
}

std::vector<LayerMapView::MarkRingDrawItem> LayerMapView::mark_ring_draw_items() const {
    std::vector<MarkRingDrawItem> out;
    if (!smooth_shown() || mark_rings_.empty() || !smooth_src_ || tiles_.empty() ||
        mark_slot_at_.size() != std::size_t{mark_side_} * mark_side_ || mark_side_ != smooth_src_->width ||
        mark_side_ != smooth_src_->height) {
        return out;
    }
    const auto z = static_cast<float>(zoom_);
    const godot::Vector2 size = get_size();
    const auto n = static_cast<int64_t>(mark_side_);
    const SmoothMap& m = *smooth_src_;
    constexpr float TAU = 6.28318530718F;
    for (uint32_t slot = 0; slot < mark_rings_.size(); ++slot) {
        const MarkRing& ring = mark_rings_[slot];
        const godot::Vector2 centre = cell_centre_position(ring.x, ring.y);
        const float circle = (static_cast<float>(ring.radius) + 0.5F) * z;
        if (centre.x + circle < -MARK_RING_PX || centre.y + circle < -MARK_RING_PX ||
            centre.x - circle > size.x + MARK_RING_PX || centre.y - circle > size.y + MARK_RING_PX) {
            continue;
        }
        const float line = circle - MARK_RING_PX / 2.0F;  // the line inside the circle, its outer edge on it
        // The cell under the line must be land and show the mark, or the cell
        // just inside the line must (always covered by the mark: the circle
        // runs over cells outside the disc near the diagonals).
        const float inner = std::max(0.0F, static_cast<float>(ring.radius) - 0.75F);
        const float step = std::max(2.0F, z / 2.0F);
        const int segments = std::max(24, static_cast<int>(std::ceil(TAU * line / step)));
        MarkRingDrawItem run;
        run.slot = slot;
        run.centre = centre;
        run.radius = circle;
        run.width = MARK_RING_PX;
        const auto flush = [&]() {
            if (run.points.size() >= 2) {
                out.push_back(run);
            }
            run.points.clear();
            run.colours.clear();
        };
        for (int k = 0; k <= segments; ++k) {
            const float a = TAU * static_cast<float>(k) / static_cast<float>(segments);
            const float ca = std::cos(a), sa = std::sin(a);
            const godot::Vector2 p = centre + godot::Vector2(ca, sa) * line;
            const bool on_view = p.x >= -z && p.y >= -z && p.x <= size.x + z && p.y <= size.y + z;
            const auto cx = static_cast<int64_t>(std::floor(static_cast<float>(ring.x) + 0.5F + ca * inner));
            const auto cy = static_cast<int64_t>(std::floor(static_cast<float>(ring.y) + 0.5F + sa * inner));
            bool drawn = on_view && cx >= 0 && cy >= 0 && cx < n && cy < n;
            std::size_t c = 0;
            if (drawn) {
                c = static_cast<std::size_t>(cy * n + cx);
                // The cell under the line is land (no ring over the sea) and it,
                // or failing that the cell just inside the line, shows the mark.
                const auto px = static_cast<int64_t>(std::floor((p.x - offset_.x) / z));
                const auto py = static_cast<int64_t>(std::floor((p.y - offset_.y) / z));
                const bool under_ok = px >= 0 && py >= 0 && px < n && py < n;
                const std::size_t u = under_ok ? static_cast<std::size_t>(py * n + px) : c;
                drawn = under_ok && m.region[u] != 0U && (mark_slot_at_[u] == slot || mark_slot_at_[c] == slot);
                c = mark_slot_at_[u] == slot ? u : c;
            }
            if (!drawn) {
                flush();
                continue;
            }
            const worldgen::inspect::Rgb base{m.rgb[c * 3U], m.rgb[c * 3U + 1U], m.rgb[c * 3U + 2U]};
            run.points.push_back(p);
            run.colours.push_back(colour_of(worldgen::inspect::land_mark_pixel(base, ring.kind, ring.old, true)));
        }
        flush();
    }
    return out;
}

std::vector<LayerMapView::RouteDrawItem> LayerMapView::river_draw_items() const {
    std::vector<RouteDrawItem> out;
    if (!smooth_shown() || rivers_.empty() || tiles_.empty()) {
        return out;
    }
    const auto z = static_cast<float>(zoom_);
    const godot::Vector2 size = get_size();
    const float margin = 8.0F / z + 1.0F;
    const float vx0 = -offset_.x / z - margin;
    const float vy0 = -offset_.y / z - margin;
    const float vx1 = (size.x - offset_.x) / z + margin;
    const float vy1 = (size.y - offset_.y) / z + margin;
    std::vector<godot::Vector2> points;
    std::vector<uint8_t> wet;
    const std::vector<godot::Rect2> boxes = plan_river_boxes();  // P6-08b L-B12
    for (const RiverStroke& s : rivers_) {
        const RouteGeometry* g = s.geometry.get();
        if (g == nullptr || g->x.empty() || g->x1 < vx0 || g->x0 > vx1 || g->y1 < vy0 || g->y0 > vy1) {
            continue;
        }
        to_screen(*g, offset_, z, points, wet);
        if (points.size() < 2) {
            continue;
        }
        RouteDrawItem item;
        item.style = RouteStyle::sea;  // not a route; river_draw_items only
        item.width = river_width_px(s.river_class, zoom_);
        item.colour = colour_of(worldgen::inspect::composite_river_colour(s.river_class));
        if (boxes.empty()) {
            item.points = points;
            out.push_back(std::move(item));
            continue;
        }
        // P6-08b L-B12: the parts of the line outside every plan box, run by run.
        std::vector<godot::Vector2> run;
        const auto flush = [&]() {
            if (run.size() >= 2U) {
                RouteDrawItem piece = item;
                piece.points = run;
                out.push_back(std::move(piece));
            }
            run.clear();
        };
        for (std::size_t i = 0; i + 1 < points.size(); ++i) {
            const godot::Vector2 a = points[i], b = points[i + 1];
            // The parameter intervals of a..b inside the boxes, then their complement.
            std::vector<std::pair<float, float>> cut;
            for (const godot::Rect2& r : boxes) {
                float t0 = 0.0F, t1 = 1.0F;
                bool hit = true;
                const godot::Vector2 dv = b - a;
                const std::array<std::pair<float, float>, 4> pq = {
                    std::pair{-dv.x, a.x - r.position.x}, std::pair{dv.x, r.position.x + r.size.x - a.x},
                    std::pair{-dv.y, a.y - r.position.y}, std::pair{dv.y, r.position.y + r.size.y - a.y}};
                for (const auto& [pp, qq] : pq) {
                    if (pp == 0.0F) {
                        hit = hit && qq >= 0.0F;
                    } else if (pp < 0.0F) {
                        t0 = std::max(t0, qq / pp);
                    } else {
                        t1 = std::min(t1, qq / pp);
                    }
                }
                if (hit && t0 < t1) {
                    cut.emplace_back(t0, t1);
                }
            }
            std::sort(cut.begin(), cut.end());
            float t = 0.0F;
            for (const auto& [c0, c1] : cut) {
                if (c1 <= t) {
                    continue;
                }
                if (c0 > t) {
                    if (run.empty()) {
                        run.push_back(a + (b - a) * t);
                    }
                    run.push_back(a + (b - a) * c0);
                }
                flush();
                t = c1;
            }
            if (t < 1.0F) {
                if (run.empty()) {
                    run.push_back(a + (b - a) * t);
                }
                run.push_back(b);
            }
        }
        flush();
    }
    return out;
}

std::vector<godot::Rect2> LayerMapView::plan_river_boxes() const {
    std::vector<godot::Rect2> out;
    if (!plans_shown() || zoom_ < PLAN_ZOOM) {
        return out;
    }
    const auto z = static_cast<float>(zoom_);
    const godot::Vector2 size = get_size();
    const godot::Rect2 view(godot::Vector2(), size);
    for (const PlanShape& s : *plan_shapes_) {
        if (s.kind != PlanShape::Kind::box || s.x.size() < 2U) {
            continue;
        }
        const godot::Vector2 from(offset_.x + s.x0 * z, offset_.y + s.y0 * z);
        const godot::Vector2 to(offset_.x + s.x1 * z, offset_.y + s.y1 * z);
        const godot::Rect2 r(from, to - from);
        if (r.intersects(view)) {
            out.push_back(r);
        }
    }
    return out;
}

void LayerMapView::draw_plan_rivers() {
    if (!plans_shown() || zoom_ < PLAN_ZOOM || tiles_.empty()) {
        return;
    }
    const auto z = static_cast<float>(zoom_);
    const godot::Vector2 size = get_size();
    const float vx0 = -offset_.x / z - 1.0F, vy0 = -offset_.y / z - 1.0F;
    const float vx1 = (size.x - offset_.x) / z + 1.0F, vy1 = (size.y - offset_.y) / z + 1.0F;
    for (const PlanShape& s : *plan_shapes_) {
        if (s.kind != PlanShape::Kind::river || s.x.size() < 2U || s.x1 < vx0 || s.x0 > vx1 || s.y1 < vy0 ||
            s.y0 > vy1) {
            continue;
        }
        const godot::Color c = colour_of(s.colour);
        const float w = std::max(1.0F, s.width_m * z / 16.0F);
        const godot::Vector2 a(offset_.x + s.x[0] * z, offset_.y + s.y[0] * z);
        const godot::Vector2 b(offset_.x + s.x[1] * z, offset_.y + s.y[1] * z);
        if (a != b) {
            draw_line(a, b, c, w, true);
        }
        draw_circle(a, w / 2.0F, c);  // the round ends of the band's discs
        draw_circle(b, w / 2.0F, c);
    }
}

// --- Highlight (P4-05 6.2) -----------------------------------------------------

void LayerMapView::set_mask(const std::vector<uint8_t>& mask, uint32_t width, uint32_t height) {
    const int64_t start = static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec());
    if (mask.empty() || width == 0 || height == 0 ||
        mask.size() != static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {
        mask_tiles_.clear();
        mask_shown_.clear();
        mask_size_ = godot::Vector2i();
        queue_redraw();
        last_mask_nsec_ = (static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec()) - start) * 1000;
        return;
    }
    const godot::Vector2i size(static_cast<int32_t>(width), static_cast<int32_t>(height));
    if (size != mask_size_ || mask_tiles_.empty()) {
        mask_size_ = size;
        mask_shown_ = mask;
        mask_tiles_.clear();
        for (int32_t ty = 0; ty < size.y; ty += TILE) {
            for (int32_t tx = 0; tx < size.x; tx += TILE) {
                Tile tile;
                tile.rect = godot::Rect2i(tx, ty, std::min(TILE, size.x - tx), std::min(TILE, size.y - ty));
                tile.texture = godot::ImageTexture::create_from_image(mask_tile_image(tile.rect));
                mask_tiles_.push_back(std::move(tile));
            }
        }
        mask_tiles_uploaded_ += static_cast<int64_t>(mask_tiles_.size());
    } else {
        for (Tile& tile : mask_tiles_) {
            bool differs = false;
            const int32_t y_end = tile.rect.position.y + tile.rect.size.y;
            const auto row_bytes = static_cast<std::size_t>(tile.rect.size.x);
            for (int32_t y = tile.rect.position.y; y < y_end && !differs; ++y) {
                const std::size_t at = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(tile.rect.position.x);
                differs = std::memcmp(mask.data() + at, mask_shown_.data() + at, row_bytes) != 0;
            }
            if (!differs) {
                continue;
            }
            for (int32_t y = tile.rect.position.y; y < y_end; ++y) {
                const std::size_t at = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(tile.rect.position.x);
                std::memcpy(mask_shown_.data() + at, mask.data() + at, row_bytes);
            }
            tile.texture->update(mask_tile_image(tile.rect));
            ++mask_tiles_uploaded_;
        }
    }
    queue_redraw();
    last_mask_nsec_ = (static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec()) - start) * 1000;
}

godot::Ref<godot::Image> LayerMapView::mask_tile_image(const godot::Rect2i& rect) const {
    const auto width = static_cast<std::size_t>(mask_size_.x);
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(rect.size.x) * rect.size.y * 2);
    uint8_t* out = data.ptrw();
    for (int32_t y = 0; y < rect.size.y; ++y) {
        const uint8_t* in = mask_shown_.data() + static_cast<std::size_t>(rect.position.y + y) * width +
                            static_cast<std::size_t>(rect.position.x);
        for (int32_t x = 0; x < rect.size.x; ++x) {
            out[0] = 0;
            out[1] = in[x] != 0 ? DIM_ALPHA : 0;
            out += 2;
        }
    }
    return godot::Image::create_from_data(rect.size.x, rect.size.y, false, godot::Image::FORMAT_LA8, data);
}

void LayerMapView::set_frames(const std::vector<int64_t>& gold, int64_t place) {
    if (gold == gold_frames_ && place == place_frame_) {
        return;
    }
    gold_frames_ = gold;
    place_frame_ = place;
    queue_redraw();
}

void LayerMapView::set_event_place(godot::Vector2i cell) {
    if (cell == event_place_) {
        return;
    }
    event_place_ = cell;
    queue_redraw();
}

// --- Markers (P4-04 8.4, 8.5) ------------------------------------------------

void LayerMapView::set_markers(const godot::Array& markers, const godot::Dictionary& glyphs) {
    const godot::Array names = glyphs.keys();
    for (int64_t i = 0; i < names.size(); ++i) {
        const godot::String name = names[i];
        const godot::CharString utf8 = name.utf8();
        const std::string key(utf8.get_data(), static_cast<std::size_t>(utf8.length()));
        if (glyphs_.count(key) != 0) {
            continue;
        }
        const godot::Dictionary glyph = glyphs[name];
        const godot::PackedByteArray cells = glyph.get("cells", godot::PackedByteArray());
        const int64_t radius = glyph.get("radius", int64_t{-1});
        const int64_t side = 2 * radius + 1;
        if (radius < 0 || radius > 64 || cells.size() != side * side) {
            continue;
        }
        GlyphCells entry;
        entry.radius = static_cast<int32_t>(radius);
        entry.cells.assign(cells.ptr(), cells.ptr() + cells.size());
        glyphs_.emplace(key, std::move(entry));
    }
    markers_.clear();
    markers_.reserve(static_cast<std::size_t>(markers.size()));
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary entry = markers[i];
        Marker marker;
        marker.x = entry.get("x", int64_t{0});
        marker.y = entry.get("y", int64_t{0});
        const godot::CharString glyph = godot::String(entry.get("glyph", godot::String())).utf8();
        marker.glyph.assign(glyph.get_data(), static_cast<std::size_t>(glyph.length()));
        marker.fill = entry.get("fill", int64_t{-1});
        marker.small = entry.get("small", false);
        // P4-05 12.1 F6: small entries and passes are hit one glyph cell
        // beyond their glyph too.
        marker.margin = marker.small || marker.glyph == "pass";
        const godot::String type = entry.get("type", godot::String());
        marker.derived = type == "derived" || type == "group";  // P6-05 15.1: a group is a derived glyph
        marker.form = static_cast<int>(int64_t(entry.get("form", int64_t{0})));
        marker.count = entry.get("count", int64_t{0});
        const int64_t ox = entry.get("offset_x", int64_t{0});
        const int64_t oy = entry.get("offset_y", int64_t{0});
        marker.offset_x = static_cast<int32_t>(std::clamp<int64_t>(ox, -64, 64));
        marker.offset_y = static_cast<int32_t>(std::clamp<int64_t>(oy, -64, 64));
        const auto it = glyphs_.find(marker.glyph);
        marker.cells = it != glyphs_.end() ? &it->second : nullptr;
        markers_.push_back(std::move(marker));
    }
    queue_redraw();
    update_marker_hover();
}

void LayerMapView::clear_markers() {
    // P6-03 18: the route overlay goes with the world's markers.
    route_cells_.clear();
    route_rgb_.clear();
    route_side_ = 0;
    route_strokes_.clear();  // P6-05a
    mark_cells_.clear();  // P6-05 16
    mark_tints_.clear();
    mark_smooth_.clear();
    mark_rings_.clear();
    mark_slot_at_.clear();
    rivers_.clear();  // P6-05b
    mark_side_ = 0;
    composed_.clear();
    markers_.clear();
    textures_.clear();
    glyphs_.clear();
    queue_redraw();
    update_marker_hover();
}

std::vector<std::pair<int64_t, std::string>> LayerMapView::group_labels() const {
    std::vector<std::pair<int64_t, std::string>> out;
    for (std::size_t i = 0; i < markers_.size(); ++i) {
        const Marker& marker = markers_[i];
        if (marker.form == 1 && marker_drawn(marker)) {
            out.emplace_back(static_cast<int64_t>(i), std::to_string(marker.count));
        }
    }
    return out;
}

int32_t LayerMapView::glyph_cell_size_at(double zoom) noexcept {
    return zoom < GLYPH_STEP_2 ? 1 : zoom < GLYPH_STEP_3 ? 2 : 3;
}

int32_t LayerMapView::glyph_cell_size() const {
    return glyph_cell_size_at(zoom_);
}

bool LayerMapView::marker_drawn(const Marker& marker) const {
    return !tiles_.empty() && marker.cells != nullptr && !(marker.small && zoom_ < SMALL_HIDDEN_BELOW) &&
           !(marker.form == 1 && zoom_ >= SITE_GROUP_ZOOM) && !(marker.form == 2 && zoom_ < SITE_GROUP_ZOOM);
}

godot::Vector2i LayerMapView::marker_centre(const Marker& marker) const {
    const double cx = std::floor(static_cast<double>(offset_.x) + (static_cast<double>(marker.x) + 0.5) * zoom_);
    const double cy = std::floor(static_cast<double>(offset_.y) + (static_cast<double>(marker.y) + 0.5) * zoom_);
    const int32_t g = glyph_cell_size();
    return {static_cast<int32_t>(cx) + marker.offset_x * g, static_cast<int32_t>(cy) + marker.offset_y * g};
}

godot::Ref<godot::ImageTexture> LayerMapView::glyph_texture(const Marker& marker, int32_t g) {
    // P6-05b: at or above VECTOR_ZOOM (with the screen-space lines on) the
    // glyph is drawn anti-aliased at the same size (cached apart, g + 100).
    const bool smooth = screen_space_routes_ && zoom_ >= VECTOR_ZOOM;
    const auto key = std::make_tuple(marker.glyph, marker.fill, smooth ? g + 100 : g);
    const auto found = textures_.find(key);
    if (found != textures_.end()) {
        return found->second;
    }
    const GlyphCells& glyph = *marker.cells;
    const int32_t side = 2 * glyph.radius + 1;
    const int32_t size = side * g;
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(size) * size * 4);
    uint8_t* out = data.ptrw();
    std::fill(out, out + data.size(), uint8_t{0});
    const auto channel = [](int64_t rgb, int shift) { return static_cast<uint8_t>((rgb >> shift) & 0xFF); };
    // MARKER_INK, but P6-08a r2 18: the friendly creature's star has a white
    // outline (CREATURE_FRIENDLY_OUTLINE).
    const std::array<uint8_t, 4> ink = marker.glyph == "friendly creature" ? std::array<uint8_t, 4>{255, 255, 255, 255}
                                                                           : std::array<uint8_t, 4>{0, 0, 0, 255};
    const auto rgba_of = [&](uint8_t cls) -> std::array<uint8_t, 4> {
        if (cls == 1) {
            return {240, 240, 240, 255};  // MARKER_HALO
        }
        if (cls == 2) {
            const int64_t fill = marker.fill < 0 ? 0xA0A0A0 : marker.fill;
            return {channel(fill, 16), channel(fill, 8), channel(fill, 0), 255};
        }
        if (cls == 3) {
            return ink;
        }
        return {0, 0, 0, 0};
    };
    if (smooth) {
        // Each pixel is the mean of 4 x 4 samples; a sample takes the class
        // of the greatest bilinear weight of the four glyph cells around it
        // (outside the glyph: none), so stair steps become slopes.
        const auto cls_at = [&](int32_t col, int32_t row) -> uint8_t {
            if (col < 0 || row < 0 || col >= side || row >= side) {
                return 0;
            }
            return glyph.cells[static_cast<std::size_t>(row) * static_cast<std::size_t>(side) + static_cast<std::size_t>(col)];
        };
        for (int32_t py = 0; py < size; ++py) {
            for (int32_t px = 0; px < size; ++px) {
                uint32_t acc[4] = {0, 0, 0, 0};
                for (int32_t sy = 0; sy < 4; ++sy) {
                    for (int32_t sx = 0; sx < 4; ++sx) {
                        const float u = (static_cast<float>(px) + (static_cast<float>(sx) + 0.5F) / 4.0F) /
                                            static_cast<float>(g) - 0.5F;
                        const float v = (static_cast<float>(py) + (static_cast<float>(sy) + 0.5F) / 4.0F) /
                                            static_cast<float>(g) - 0.5F;
                        const auto c0 = static_cast<int32_t>(std::floor(u));
                        const auto r0 = static_cast<int32_t>(std::floor(v));
                        const float fu = u - static_cast<float>(c0);
                        const float fv = v - static_cast<float>(r0);
                        const uint8_t cs[4] = {cls_at(c0, r0), cls_at(c0 + 1, r0), cls_at(c0, r0 + 1), cls_at(c0 + 1, r0 + 1)};
                        const float ws[4] = {(1 - fu) * (1 - fv), fu * (1 - fv), (1 - fu) * fv, fu * fv};
                        float best = -1.0F;
                        uint8_t pick = 0;
                        for (int a = 0; a < 4; ++a) {
                            float sum = 0.0F;
                            for (int b = 0; b < 4; ++b) {
                                sum += cs[b] == cs[a] ? ws[b] : 0.0F;
                            }
                            // Ties go to the higher class, so ink and fill keep their width.
                            if (sum > best + 1e-6F || (sum > best - 1e-6F && cs[a] > pick)) {
                                best = sum;
                                pick = cs[a];
                            }
                        }
                        const std::array<uint8_t, 4> c = rgba_of(pick == 4 ? uint8_t{0} : pick);
                        for (int k = 0; k < 3; ++k) {
                            acc[k] += uint32_t{c[static_cast<std::size_t>(k)]} * c[3] / 255U;
                        }
                        acc[3] += c[3];
                    }
                }
                uint8_t* p = out + (static_cast<int64_t>(py) * size + px) * 4;
                if (acc[3] > 0) {
                    for (int k = 0; k < 3; ++k) {
                        p[k] = static_cast<uint8_t>(std::min<uint32_t>(255U, acc[k] * 255U / acc[3]));
                    }
                    p[3] = static_cast<uint8_t>(acc[3] / 16U);
                }
            }
        }
    }
    for (int32_t row = 0; row < side && !smooth; ++row) {
        for (int32_t col = 0; col < side; ++col) {
            const uint8_t cls = glyph.cells[static_cast<std::size_t>(row) * static_cast<std::size_t>(side) +
                                            static_cast<std::size_t>(col)];
            std::array<uint8_t, 4> rgba{0, 0, 0, 0};
            if (cls == 1) {
                rgba = {240, 240, 240, 255};  // MARKER_HALO
            } else if (cls == 2) {
                const int64_t fill = marker.fill < 0 ? 0xA0A0A0 : marker.fill;
                rgba = {channel(fill, 16), channel(fill, 8), channel(fill, 0), 255};
            } else if (cls == 3) {
                rgba = ink;
            } else {
                continue;  // 0 none, 4 interior: the map shows
            }
            for (int32_t py = row * g; py < (row + 1) * g; ++py) {
                for (int32_t px = col * g; px < (col + 1) * g; ++px) {
                    uint8_t* p = out + (static_cast<int64_t>(py) * size + px) * 4;
                    std::copy(rgba.begin(), rgba.end(), p);
                }
            }
        }
    }
    const godot::Ref<godot::Image> image =
        godot::Image::create_from_data(size, size, false, godot::Image::FORMAT_RGBA8, data);
    godot::Ref<godot::ImageTexture> texture = godot::ImageTexture::create_from_image(image);
    textures_.emplace(key, texture);
    return texture;
}

godot::Vector2i LayerMapView::get_marker_screen_position(int64_t index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= markers_.size() ||
        !marker_drawn(markers_[static_cast<std::size_t>(index)])) {
        return {-1, -1};
    }
    return marker_centre(markers_[static_cast<std::size_t>(index)]);
}

int64_t LayerMapView::marker_at(godot::Vector2 position) const {
    if (markers_.empty() || tiles_.empty()) {
        return -1;
    }
    const int32_t g = glyph_cell_size();
    const int32_t half = g / 2;
    const auto px = static_cast<int64_t>(std::floor(position.x));
    const auto py = static_cast<int64_t>(std::floor(position.y));
    // floor division for negative offsets
    const auto cell_of = [g](int64_t d) {
        return d >= 0 ? d / g : -((-d + g - 1) / g);
    };
    // The topmost first: the towers (drawn last), then the artifacts, the
    // order seats, the guild houses, the shrines and temples, then the rest, each in reverse
    // list order (draw_layer). P6-04 17: the derived sites, first in the
    // list and below every other glyph, are hit last; of several, the one
    // first in the list (the smallest id).
    int64_t derived_hit = -1;
    for (std::size_t k = static_cast<std::size_t>(DRAW_LAYERS) * markers_.size(); k-- > 0;) {
        const std::size_t i = k % markers_.size();
        const Marker& marker = markers_[i];
        if (!marker_drawn(marker) || on_top(marker) != static_cast<int>(k / markers_.size())) {
            continue;
        }
        const godot::Vector2i c = marker_centre(marker);
        const int64_t dx = cell_of(px - c.x + half);
        const int64_t dy = cell_of(py - c.y + half);
        const int64_t r = marker.cells->radius;
        const int64_t reach = marker.margin ? 1 : 0;  // F6: Chebyshev margin in glyph cells
        if (dx < -r - reach || dx > r + reach || dy < -r - reach || dy > r + reach) {
            continue;
        }
        const auto side = static_cast<std::size_t>(2 * r + 1);
        const auto cell_set = [&](int64_t cx, int64_t cy) {
            return cx >= -r && cx <= r && cy >= -r && cy <= r &&
                   marker.cells->cells[static_cast<std::size_t>(cy + r) * side + static_cast<std::size_t>(cx + r)] != 0;
        };
        bool hit = cell_set(dx, dy);
        for (int64_t ny = dy - reach; ny <= dy + reach && !hit; ++ny) {
            for (int64_t nx = dx - reach; nx <= dx + reach && !hit; ++nx) {
                hit = cell_set(nx, ny);
            }
        }
        if (hit) {
            if (!marker.derived) {
                return derived_hit >= 0 ? derived_hit : static_cast<int64_t>(i);
            }
            derived_hit = static_cast<int64_t>(i);
        }
    }
    return derived_hit;
}

void LayerMapView::_gui_input(const godot::Ref<godot::InputEvent>& event) {
    const godot::Ref<godot::InputEventMouseButton> button = event;
    if (button.is_valid()) {
        const auto index = button->get_button_index();
        if (button->is_pressed() &&
            (index == godot::MOUSE_BUTTON_WHEEL_UP || index == godot::MOUSE_BUTTON_WHEEL_DOWN)) {
            // P6-05b: the wheel sets a target; the zoom eases to it over a few
            // frames about the pointer (a trackpad's fractional steps too).
            const double factor = index == godot::MOUSE_BUTTON_WHEEL_UP ? WHEEL_FACTOR : 1.0 / WHEEL_FACTOR;
            const double steps = button->get_factor() > 0.0F ? static_cast<double>(button->get_factor()) : 1.0;
            if (!zoom_animating_) {
                zoom_target_ = zoom_;
            }
            zoom_target_ = std::clamp(zoom_target_ * std::pow(factor, steps), MIN_ZOOM, MAX_ZOOM);
            zoom_anchor_ = button->get_position();
            zoom_animating_ = true;
            set_process_internal(true);
            accept_event();
        } else if (index == godot::MOUSE_BUTTON_LEFT || index == godot::MOUSE_BUTTON_MIDDLE) {
            if (button->is_pressed() && button->is_double_click()) {
                fit_to_view();
            }
            dragging_ = button->is_pressed();
            accept_event();
            // P4-05 5.5: a left press and release without a drag is a click.
            if (index == godot::MOUSE_BUTTON_LEFT) {
                if (button->is_pressed()) {
                    pressing_ = true;
                    press_cancelled_ = button->is_double_click();
                    press_position_ = button->get_position();
                } else if (pressing_) {
                    pressing_ = false;
                    const bool moved = (button->get_position() - press_position_).length() >= CLICK_SLOP;
                    if (!press_cancelled_ && !moved) {
                        update_hover(button->get_position());
                        const godot::Vector2i cell = cell_at(button->get_position());
                        emit_signal("cell_clicked", cell.x, cell.y, marker_at(button->get_position()));
                        return;
                    }
                }
            }
        }
        update_hover(button->get_position());
        return;
    }
    const godot::Ref<godot::InputEventMouseMotion> motion = event;
    if (motion.is_valid()) {
        if (pressing_ && (motion->get_position() - press_position_).length() >= CLICK_SLOP) {
            press_cancelled_ = true;
        }
        if (dragging_) {
            auto_fit_ = false;
            offset_ += motion->get_relative();
            queue_redraw();
            accept_event();
        }
        update_hover(motion->get_position());
    }
}

void LayerMapView::_notification(int what) {
    if (what == NOTIFICATION_INTERNAL_PROCESS && zoom_animating_) {
        // P6-05b: ease toward the wheel's target zoom.
        const double dt = std::clamp(get_process_delta_time(), 0.0, 0.1);
        const double k = 1.0 - std::exp(-ZOOM_EASE_RATE * dt);
        double next = zoom_ * std::pow(zoom_target_ / zoom_, k);
        if (std::fabs(std::log(zoom_target_ / next)) < 0.002) {
            next = zoom_target_;
            zoom_animating_ = false;
            set_process_internal(false);
        }
        zoom_about(zoom_anchor_, next / zoom_);
        return;
    }
    if (what == NOTIFICATION_RESIZED && auto_fit_) {
        apply_fit();
    } else if (what == NOTIFICATION_MOUSE_EXIT) {
        mouse_inside_ = false;
        if (hovered_ != godot::Vector2i(-1, -1)) {
            hovered_ = godot::Vector2i(-1, -1);
            emit_signal("cell_hovered", -1, -1);
        }
        update_marker_hover();
    }
}

void LayerMapView::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::MethodInfo;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_image", "image"), &LayerMapView::set_image);
    ClassDB::bind_method(D_METHOD("get_image"), &LayerMapView::get_image);
    ClassDB::bind_method(D_METHOD("clear_image"), &LayerMapView::clear_image);
    ClassDB::bind_method(D_METHOD("fit_to_view"), &LayerMapView::fit_to_view);
    ClassDB::bind_method(D_METHOD("set_zoom", "zoom"), &LayerMapView::set_zoom);
    ClassDB::bind_method(D_METHOD("get_zoom"), &LayerMapView::get_zoom);
    ClassDB::bind_method(D_METHOD("get_shown_rect"), &LayerMapView::get_shown_rect);
    ClassDB::bind_method(D_METHOD("set_markers", "markers", "glyphs"), &LayerMapView::set_markers);
    ClassDB::bind_method(D_METHOD("clear_markers"), &LayerMapView::clear_markers);
    ClassDB::bind_method(D_METHOD("get_marker_screen_position", "index"), &LayerMapView::get_marker_screen_position);
    ClassDB::bind_method(D_METHOD("get_hovered_marker"), &LayerMapView::get_hovered_marker);
    ADD_SIGNAL(MethodInfo("cell_hovered", PropertyInfo(Variant::INT, "x"), PropertyInfo(Variant::INT, "y")));
    ADD_SIGNAL(MethodInfo("marker_hovered", PropertyInfo(Variant::INT, "index")));
    ADD_SIGNAL(MethodInfo("cell_clicked", PropertyInfo(Variant::INT, "x"), PropertyInfo(Variant::INT, "y"),
                          PropertyInfo(Variant::INT, "marker_index")));
}

}  // namespace unmapped
