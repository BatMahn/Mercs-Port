#version 450
layout(set = 2, binding = 0) uniform sampler2D u_scene;
layout(set = 2, binding = 1) uniform sampler2D u_dos_tab;
layout(std140, set = 3, binding = 0) uniform RainDraw { ivec4 u_alpha_mode; };
layout(location = 0) flat in vec4 endpoints;
layout(location = 0) out vec4 out_colour;

// MW2.EXE 0x68051 starts the 0.32 accumulator at half a pixel
// and walks both endpoints along the major axis, even when clipped.
bool line_pixel(ivec2 p, ivec2 a, ivec2 b) {
    ivec2 delta = b - a, extent = abs(delta);
    if (delta.x == 0) return p.x == a.x && p.y >= min(a.y,b.y) && p.y <= max(a.y,b.y);
    if (delta.y == 0) return p.y == a.y && p.x >= min(a.x,b.x) && p.x <= max(a.x,b.x);

    bool horizontal = extent.x > extent.y;
    int i = horizontal ? (p.x - a.x) * sign(delta.x) : (p.y - a.y) * sign(delta.y);
    uint major = uint(horizontal ? extent.x : extent.y);
    if (i < 0 || uint(i) > major) return false;
    uint remainder = uint(horizontal ? extent.y : extent.x);
    uint increment = 0u;
    if (remainder == major) increment = 0xffffffffu;
    else {
        for (int bit = 0; bit < 32; ++bit) {
            remainder <<= 1;
            increment <<= 1;
            if (remainder >= major) {
                remainder -= major;
                increment |= 1u;
            }
        }
    }
    uint hi, lo;
    // Split the unsigned product into 16-bit pieces for all GPU backends.
    uint il = uint(i) & 0xffffu, ih = uint(i) >> 16;
    uint sl = increment & 0xffffu, sh = increment >> 16;
    uint low = il * sl, mid = il * sh + ih * sl;
    lo = low + (mid << 16);
    hi = ih * sh + (mid >> 16) + (mid < il * sh ? 0x10000u : 0u) + (lo < low ? 1u : 0u);
    int offset = int(hi + (lo >= 0x80000000u ? 1u : 0u));
    return horizontal ? p.y == a.y + sign(delta.y) * offset : p.x == a.x + sign(delta.x) * offset;
}

void main() {
    ivec2 start = ivec2(endpoints.xy);
    if (!line_pixel(ivec2(gl_FragCoord.xy), start, ivec2(endpoints.zw))) discard;
    if (u_alpha_mode.x == 1) {
        // Additive pass makes the covered pixels opaque while preserving RGB.
        out_colour = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    // DOS Mercs 0x165df reads the index at the start of the streak.
    ivec2 size = textureSize(u_scene, 0);
    int next_index = 0;
    if (all(greaterThanEqual(start, ivec2(0))) && all(lessThan(start, size))) {
        vec4 scene = texelFetch(u_scene, start, 0);
        // A streak can produce 15 shades in each ramp. Save the index
        // in alpha so a later streak can read it even when shades share RGB.
        int code = int(round(scene.a * 255.0));
        int index = code + code / 15 + 1;
        if (u_alpha_mode.y == 0 || code >= 240 ||
                any(notEqual(scene.rgb, texelFetch(u_dos_tab, ivec2(index, 16), 0).rgb))) {
            float best_error = 4.0;
            index = 0;
            for (int i = 0; i < 256; ++i) {
                vec3 delta = scene.rgb - texelFetch(u_dos_tab, ivec2(i, 16), 0).rgb;
                float error = dot(delta, delta);
                if (error < best_error) {
                    index = i;
                    best_error = error;
                    if (error == 0.0) break;
                }
            }
        }
        next_index = index + ((index & 15) == 15 ? -1 : 1);
    }
    float alpha = u_alpha_mode.x == 2 || next_index == 0
        ? 1.0 : float(next_index - next_index / 16 - 1) / 255.0;
    out_colour = vec4(texelFetch(u_dos_tab, ivec2(next_index, 16), 0).rgb, alpha);
}
