#version 330 core

in vec2 TexCoord;
out vec4 FragColor;

uniform sampler2D uTexture;  // Must match C++ code
uniform vec4 textColor;

void main() {
    // Sample the texture
    vec4 texColor = texture(uTexture, TexCoord);
    float alpha = texColor.r;
    
    FragColor = vec4(textColor.rgb, alpha * textColor.a);
    
}