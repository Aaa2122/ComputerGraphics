#version 430 core

in vec3 vTexCoord;

out vec4 FragColor;

uniform samplerCube uCubemap;

void main()
{
    vec3 color = pow(texture(uCubemap, vTexCoord).rgb, vec3(2.2));
    FragColor = vec4(color, 1.0);
}
