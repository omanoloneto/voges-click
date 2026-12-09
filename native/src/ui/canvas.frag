#version 440

layout(location = 0) in vec2 v_texcoord;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform View {
    mat4 transform;
    float checker;
};

// pré-multiplicado: o filtro de textura não espalha a cor dos pixels transparentes
layout(binding = 1) uniform sampler2D tile;

void main()
{
    vec4 color = texture(tile, v_texcoord);
    // o xadrez de onde a figura é transparente, em quadrados fixos na tela
    vec2 cell = floor(gl_FragCoord.xy / checker);
    float shade = mod(cell.x + cell.y, 2.0) < 1.0 ? 1.0 : 0.82;
    fragColor = vec4(color.rgb + vec3(shade) * (1.0 - color.a), 1.0);
}
