#version 440

// O retângulo da figura, em pixels da figura.
layout(location = 0) in vec2 position;

layout(std140, binding = 0) uniform View {
    mat4 transform;
    vec2 target;
    float checker;
};

void main()
{
    gl_Position = transform * vec4(position, 0.0, 1.0);
}
