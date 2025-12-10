#version 330 core

layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aTexCoord;

out vec2 TexCoord;

uniform vec2 uScale;
uniform vec2 uOffset;
uniform int isHUD;

void main() {
    vec2 pos = aPos;
    
    if (isHUD == 1) {
        pos = aPos * uScale + uOffset;
    }
    
    gl_Position = vec4(pos, 0.0, 1.0);
    TexCoord = aTexCoord;
}