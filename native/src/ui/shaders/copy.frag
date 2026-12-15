#version 440

// Copia o que foi composto até aqui para o outro alvo.
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform View {
    mat4 transform;
    vec2 target;
    float checker;
};
layout(binding = 2) uniform sampler2D backdrop;

void main()
{
    fragColor = texture(backdrop, gl_FragCoord.xy / target);
}
