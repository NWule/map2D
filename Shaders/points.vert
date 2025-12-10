#version 330 core
layout(location = 0) in vec2 inPos;

uniform vec2 uOffset;
uniform vec2 uScale;

void main()
{
    vec2 finalPos = (inPos * 2.0 - 1.0) * uScale + uOffset;
    gl_Position = vec4(finalPos, 0.0, 1.0);
}