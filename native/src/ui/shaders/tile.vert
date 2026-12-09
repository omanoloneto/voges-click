#version 440

// Um tile de uma camada: posição em pixels da figura, coordenada da textura,
// e a opacidade e o modo da camada.
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texcoord;
layout(location = 2) in vec2 look;

layout(location = 0) out vec2 v_texcoord;
layout(location = 1) out vec2 v_look;

layout(std140, binding = 0) uniform View {
    mat4 transform;
    vec2 target;
    float checker;
};

void main()
{
    v_texcoord = texcoord;
    v_look = look;
    gl_Position = transform * vec4(position, 0.0, 1.0);
}
