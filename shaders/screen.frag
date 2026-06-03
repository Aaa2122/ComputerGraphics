#version 330 core

in vec2 vTexcoord;

out vec4 FragColor;

uniform sampler2D uSceneTexture;
uniform int uPostMode;

vec3 linearToSrgb(vec3 color)
{
    return pow(max(color, vec3(0.0)), vec3(1.0 / 2.2));
}

void main()
{
    vec3 color = texture(uSceneTexture, vTexcoord).rgb;

    if (uPostMode == 1) {
        float gray = dot(color, vec3(0.2126, 0.7152, 0.0722));
        color = vec3(gray);
    } else if (uPostMode == 2) {
        vec2 centeredUv = vTexcoord * 2.0 - 1.0;
        float vignette = smoothstep(1.25, 0.25, dot(centeredUv, centeredUv));
        color *= vignette;
    }

    FragColor = vec4(linearToSrgb(color), 1.0);
}
