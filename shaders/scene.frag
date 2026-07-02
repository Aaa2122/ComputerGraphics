#version 430 core

in vec3 vWorldPos;
in vec3 vWorldNormal;
in vec2 vTexcoord;

out vec4 FragColor;

uniform vec3  uAmbient;
uniform vec3  uDiffuse;
uniform vec3  uSpecular;
uniform float uShininess;
uniform bool  uHasDiffuseTexture;
uniform sampler2D uDiffuseTexture;

uniform vec3 uLightPosition;
uniform vec3 uLightColor;
uniform vec3 uCameraPosition;

uniform vec3 uSkyColor;
uniform vec3 uGroundColor;
uniform samplerCube uEnvMap;

uniform float uFresnelF0;
uniform float uRimStrength;

const float GAMMA = 2.2;

// approximation de Schlick : F = F0+(1-F0)(1-cos)^5
float FresnelSchlick(float cosTheta, float f0)
{
    return f0+(1.0-f0)*pow(1.0-cosTheta, 5.0);
}

void main()
{
    vec3 kd = pow(uDiffuse, vec3(GAMMA));
    if (uHasDiffuseTexture) {
        kd *= pow(texture(uDiffuseTexture, vTexcoord).rgb, vec3(GAMMA));
    }
    vec3 ka = pow(uAmbient, vec3(GAMMA));
    vec3 ks = pow(uSpecular, vec3(GAMMA));
    vec3 lightColor = pow(uLightColor, vec3(GAMMA));

    vec3 N = normalize(vWorldNormal);
    vec3 L = normalize(uLightPosition-vWorldPos);
    vec3 V = normalize(uCameraPosition-vWorldPos);
    vec3 H = normalize(L+V);

    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);

    // Fresnel indirect (angle normale/vue) et direct (angle half-vector/vue)
    float fresnelIndirect = FresnelSchlick(NdotV, uFresnelF0);
    float fresnelDirect = FresnelSchlick(max(dot(H, V), 0.0), uFresnelF0);

    // diffuse indirecte : ambiante hemispherique (mix sol/ciel selon la normale)
    vec3 skyColor = pow(uSkyColor, vec3(GAMMA));
    vec3 groundColor = pow(uGroundColor, vec3(GAMMA));
    float hemisphereFactor = N.y*0.5+0.5;
    vec3 indirectDiffuse = mix(groundColor, skyColor, hemisphereFactor)*kd*(ka+vec3(0.25))
                        *(1.0-fresnelIndirect);

    // speculaire indirecte : environment mapping
    vec3 R = reflect(-V, N);
    vec3 envColor = pow(texture(uEnvMap, R).rgb, vec3(GAMMA));
    vec3 indirectSpecular = envColor*ks*fresnelIndirect;

    vec3 diffuse = NdotL*kd*lightColor*(1.0-fresnelDirect);

    vec3 specular = vec3(0.0);
    if (NdotL > 0.0) {
        specular = pow(max(dot(N, H), 0.0), uShininess)*ks*lightColor*fresnelDirect;
    }

    // back-lighting : silhouette eclairee quand la lumiere est derriere l'objet
    float rim = pow(1.0-NdotV, 4.0)*max(dot(L, -V), 0.0);
    vec3 backLight = uRimStrength*rim*kd*lightColor;

    // sortie lineaire, la conversion sRGB se fait dans la passe post-traitement
    vec3 color = indirectDiffuse+indirectSpecular+diffuse+specular+backLight;
    FragColor = vec4(color, 1.0);
}
