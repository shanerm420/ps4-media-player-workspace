#version 450
#extension GL_ARB_separate_shader_objects : enable

layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 out_color;

/* 128-byte constant buffer, matching struct SynthUniforms in src/main.c.
 *
 * The twenty-four bar heights are declared as six vec4s, NOT as `float
 * bars[24]`. In a std140 uniform block an array of floats has a 16-byte
 * stride, so the Designer's array form put `time` at byte 384 of a 128-byte
 * buffer -- measured from the compiler's own OpMemberDecorate offsets:
 * m0=0 (bars, stride 16), m1=384 (time), m2=388 (bass), ... m5=400 (aspect).
 * That is a 256-byte read past the end of the buffer, and it would have
 * frozen the water (time never changes) and pinned the kaleidoscope to six
 * segments (mid_avg read as garbage).
 *
 * Six vec4s are contiguous at 0,16,32,48,64,80, so the scalars land at
 * 96/100/104/108/112 -- exactly the C layout. No array is indexed here, which
 * also keeps clear of the shadPS4 extended-userdata abort that the previous
 * shader's pick_bar() comment records.
 *
 * NOTE: this look does not draw the bars. They are still filled by the CPU
 * and now only feed bass_avg / mid_avg / high_avg. */
layout(binding = 0) uniform Params {
    vec4 bars0;     /* bytes   0..15  bars  0..3  */
    vec4 bars1;     /* bytes  16..31  bars  4..7  */
    vec4 bars2;     /* bytes  32..47  bars  8..11 */
    vec4 bars3;     /* bytes  48..63  bars 12..15 */
    vec4 bars4;     /* bytes  64..79  bars 16..19 */
    vec4 bars5;     /* bytes  80..95  bars 20..23 */
    float time;     /* byte   96 */
    float bass_avg; /* byte  100 */
    float mid_avg;  /* byte  104 */
    float high_avg; /* byte  108 */
    float aspect;   /* byte  112 */
} p;

#define PI 3.14159265359

// Fast polar folding for the kaleidoscope
vec2 kaleidoscope_fold(vec2 uv, float segments) {
    vec2 centered = uv - 0.5;

    // The Designer declared `aspect` for this buffer but never applied it.
    // Without it, 1920x1080 stretches the fold horizontally and every ring
    // renders as an ellipse. Scaling x by aspect makes one uv unit the same
    // number of pixels on both axes.
    centered.x *= p.aspect;

    float r = length(centered);
    float a = atan(centered.y, centered.x);

    // Fold the angle into a slice
    float slice = 2.0 * PI / segments;
    a = mod(a, slice);
    a = abs(a - slice * 0.5); // Mirror the slice

    return vec2(cos(a), sin(a)) * r;
}

void main() {
    vec2 uv = v_uv;

    // 1. Kaleidoscope Math (Driven by mid_avg)
    float segments = 6.0 + floor(p.mid_avg * 6.0);
    vec2 folded_uv = kaleidoscope_fold(uv, segments);

    // 2. Water Ripple Math (Driven by bass_avg and time)
    float ripple = sin(folded_uv.x * 20.0 + p.time * 2.0) * cos(folded_uv.y * 20.0 + p.time * 1.5);
    float pulse = p.bass_avg * 0.5;

    // 3. Color Palette
    vec3 colorA = vec3(0.8, 0.1, 0.9); // Magenta
    vec3 colorB = vec3(0.1, 0.8, 0.9); // Cyan

    float mixVal = (ripple * 0.5 + 0.5) + pulse + (p.high_avg * 0.2);
    vec3 final_color = mix(colorA, colorB, clamp(mixVal, 0.0, 1.0));

    // 4. Bloom and Edges (Driven by high_avg)
    float edge = smoothstep(0.4, 0.5, abs(ripple)) * p.high_avg;
    final_color += vec3(edge);
    out_color = vec4(final_color, 1.0);
}
