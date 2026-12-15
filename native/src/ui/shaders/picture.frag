#version 440

// A figura composta sobre o xadrez de onde ela é transparente.
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform View {
    mat4 transform;
    vec2 target;
    float checker;
};
layout(binding = 2) uniform sampler2D backdrop;

void main()
{
    vec4 color = texture(backdrop, gl_FragCoord.xy / target);
    vec2 cell = floor(gl_FragCoord.xy / checker);
    float shade = mod(cell.x + cell.y, 2.0) < 1.0 ? 1.0 : 0.82;
    fragColor = vec4(color.rgb + vec3(shade) * (1.0 - color.a), 1.0);
}
