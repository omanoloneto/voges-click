#version 440

// Os outros 16 modos, com as contas de domain/blending.cpp: a camada sobre o
// que já foi composto embaixo dela, lido do alvo anterior.
layout(location = 0) in vec2 v_texcoord;
layout(location = 1) in vec2 v_look;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform View {
    mat4 transform;
    vec2 target;
    float checker;
};
layout(binding = 1) uniform sampler2D tile;
layout(binding = 2) uniform sampler2D backdrop;

float channel(int mode, float b, float s)
{
    switch (mode) {
    case 1: return min(b, s);
    case 2: return b * s;
    case 3: return b >= 1.0 ? 1.0 : (s <= 0.0 ? 0.0 : 1.0 - min(1.0, (1.0 - b) / s));
    case 4: return max(b, s);
    case 5: return b + s - b * s;
    case 6: return b <= 0.0 ? 0.0 : (s >= 1.0 ? 1.0 : min(1.0, b / (1.0 - s)));
    case 8: return b <= 0.5 ? b * 2.0 * s : s + (2.0 * b - 1.0) - s * (2.0 * b - 1.0);
    case 9: {
        if (s <= 0.5) {
            return b - (1.0 - 2.0 * s) * b * (1.0 - b);
        }
        float lifted = b <= 0.25 ? ((16.0 * b - 12.0) * b + 4.0) * b : sqrt(b);
        return b + (2.0 * s - 1.0) * (lifted - b);
    }
    case 10: return s <= 0.5 ? b * 2.0 * s : b + (2.0 * s - 1.0) - b * (2.0 * s - 1.0);
    case 11: return abs(b - s);
    case 12: return b + s - 2.0 * b * s;
    default: return s;
    }
}

float luminosityOf(vec3 c) { return 0.3 * c.r + 0.59 * c.g + 0.11 * c.b; }
float saturationOf(vec3 c) { return max(max(c.r, c.g), c.b) - min(min(c.r, c.g), c.b); }

vec3 withLuminosity(vec3 c, float l)
{
    vec3 moved = c + (l - luminosityOf(c));
    float low = min(min(moved.r, moved.g), moved.b);
    float high = max(max(moved.r, moved.g), moved.b);
    if (low < 0.0) {
        moved = l + (moved - l) * l / (l - low);
    }
    if (high > 1.0) {
        moved = l + (moved - l) * (1.0 - l) / (high - l);
    }
    return moved;
}

vec3 withSaturation(vec3 c, float s)
{
    float low = min(min(c.r, c.g), c.b);
    float high = max(max(c.r, c.g), c.b);
    return high <= low ? vec3(0.0) : (c - low) * s / (high - low);
}

vec3 mixed(int mode, vec3 b, vec3 s)
{
    switch (mode) {
    case 13: return withLuminosity(withSaturation(s, saturationOf(b)), luminosityOf(b));
    case 14: return withLuminosity(withSaturation(b, saturationOf(s)), luminosityOf(b));
    case 15: return withLuminosity(s, luminosityOf(b));
    case 16: return withLuminosity(b, luminosityOf(s));
    default: return vec3(channel(mode, b.r, s.r), channel(mode, b.g, s.g), channel(mode, b.b, s.b));
    }
}

void main()
{
    vec4 src = texture(tile, v_texcoord) * v_look.x;
    vec4 dst = texture(backdrop, gl_FragCoord.xy / target);
    int mode = int(v_look.y + 0.5);
    // o dodge linear soma as duas tintas, cor e alfa, e para no máximo
    if (mode == 7) {
        fragColor = vec4(min(vec3(1.0), src.rgb + dst.rgb), min(1.0, src.a + dst.a));
        return;
    }
    vec3 over = src.a > 0.0 ? src.rgb / src.a : vec3(0.0);
    vec3 under = dst.a > 0.0 ? dst.rgb / dst.a : vec3(0.0);
    // onde só um dos dois pinta, fica a cor dele
    vec3 both = dst.a > 0.0 ? mixed(mode, under, over) : over;
    vec3 color = src.rgb * (1.0 - dst.a) + dst.rgb * (1.0 - src.a) + src.a * dst.a * both;
    fragColor = vec4(color, src.a + dst.a - src.a * dst.a);
}
