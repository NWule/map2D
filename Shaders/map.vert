#version 330 core
layout(location = 0) in vec2 aPos; 
layout(location = 1) in vec2 aUV;  
out vec2 fragUV;

uniform vec2 uOffset; 
uniform vec2 uScale;   

void main()
{
    // SIMPLEST: Just use this transformation
    vec2 pos = aPos * uScale + uOffset;
    gl_Position = vec4(pos, 0.0, 1.0);
    fragUV = aUV;
}