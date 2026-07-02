#version 430 core

in vec2 vTexcoord;

out vec4 FragColor;

uniform sampler2D uSceneTexture;
uniform int uPostMode;

void main()
{
    vec3 color = texture(uSceneTexture, vTexcoord).rgb;

    // conversion lineaire -> sRGB, le rendu de la scene est reste lineaire
    color = pow(color, vec3(1.0/2.2));

    if (uPostMode == 1) {
        float luminance = dot(color, vec3(0.2125, 0.7154, 0.0721));
        color = vec3(luminance);
    } else if (uPostMode == 2) {
        color = vec3(
            dot(color, vec3(0.393, 0.769, 0.189)),
            dot(color, vec3(0.349, 0.686, 0.168)),
            dot(color, vec3(0.272, 0.534, 0.131)));
    } else if (uPostMode == 3) {
        float moyenne = (color.r+color.g+color.b)/3.0;
        color = vec3(moyenne > 0.5 ? 1.0 : 0.0);
    }

    FragColor = vec4(color, 1.0);
}
