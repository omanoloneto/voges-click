#version 440

// O alvo inteiro: a posição já vem em coordenadas de recorte.
layout(location = 0) in vec2 position;

void main()
{
    gl_Position = vec4(position, 0.0, 1.0);
}
