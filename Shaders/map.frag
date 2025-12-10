#version 330 core
in vec2 fragUV;
out vec4 FragColor;

uniform sampler2D uTexture;
uniform bool isHUD;

void main()
{
    vec4 texColor = texture(uTexture, fragUV);

    if(isHUD && texColor.a < 0.1)
        discard;

    if(!isHUD) {
        // Try a lighter gamma correction
        texColor.rgb = pow(texColor.rgb, vec3(1.0/1.8)); // Less darkening
    }

    FragColor = texColor;
}