#version 430 core

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexcoord;
layout(location = 3) in vec3 aInstanceColor;
layout(location = 4) in mat4 aInstanceWorld;

layout(std140, binding = 0) uniform CameraData {
    mat4 uView;
    mat4 uProjection;
};

out vec3 vWorldPos;
out vec3 vWorldNormal;
out vec2 vTexcoord;
out vec3 vInstanceColor;

void main()
{
    vec4 worldPos = aInstanceWorld*vec4(aPosition, 1.0);
    vWorldPos = worldPos.xyz;
    // scale uniforme pour les instances, mat3 suffit (normalisee au fragment)
    vWorldNormal = mat3(aInstanceWorld)*aNormal;
    vTexcoord = aTexcoord;
    vInstanceColor = aInstanceColor;
    gl_Position = uProjection*uView*worldPos;
}
