#version 330 core

in vec3 vWorldPosition;
in vec3 vWorldNormal;
in vec2 vTexcoord;

out vec4 FragColor;

uniform vec3 uMaterialAmbient;
uniform vec3 uMaterialDiffuse;
uniform vec3 uMaterialSpecular;
uniform float uMaterialShininess;
uniform bool uHasDiffuseTexture;
uniform sampler2D uDiffuseTexture;

uniform vec3 uLightPosition;
uniform vec3 uLightColor;
uniform vec3 uCameraPosition;
uniform vec3 uSkyColor;
uniform vec3 uGroundColor;

void main()
{
    vec3 normal = normalize(vWorldNormal);
    vec3 lightDirection = normalize(uLightPosition - vWorldPosition);
    vec3 viewDirection = normalize(uCameraPosition - vWorldPosition);
    vec3 halfDirection = normalize(lightDirection + viewDirection);

    vec3 textureColor = uHasDiffuseTexture ? texture(uDiffuseTexture, vTexcoord).rgb : vec3(1.0);
    vec3 diffuseBase = uMaterialDiffuse * textureColor;

    float nDotL = max(dot(normal, lightDirection), 0.0);
    float specPower = 0.0;
    if (nDotL > 0.0) {
        specPower = pow(max(dot(normal, halfDirection), 0.0), uMaterialShininess);
    }

    float hemisphere = normal.y * 0.5 + 0.5;
    vec3 indirectLight = mix(uGroundColor, uSkyColor, hemisphere);
    vec3 indirectDiffuse = diffuseBase * indirectLight * (uMaterialAmbient + vec3(0.12));
    vec3 diffuse = nDotL * diffuseBase * uLightColor;
    vec3 specular = specPower * uMaterialSpecular * uLightColor;

    FragColor = vec4(indirectDiffuse + diffuse + specular, 1.0);
}
