#version 440

// O modo normal: a mistura do hardware faz o resto, com cores pré-multiplicadas.
layout(location = 0) in vec2 v_texcoord;
layout(location = 1) in vec2 v_look;
layout(location = 0) out vec4 fragColor;

layout(binding = 1) uniform sampler2D tile;

void main()
{
    fragColor = texture(tile, v_texcoord) * v_look.x;
}
