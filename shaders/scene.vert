#version 430 core

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexcoord;

layout(std140, binding = 0) uniform CameraData {
    mat4 uView;
    mat4 uProjection;
};

uniform mat4 uWorld;
uniform mat3 uNormalMatrix;

out vec3 vWorldPos;
out vec3 vWorldNormal;
out vec2 vTexcoord;

void main()
{
    vec4 worldPos = uWorld*vec4(aPosition, 1.0);
    vWorldPos = worldPos.xyz;
    vWorldNormal = uNormalMatrix*aNormal;
    vTexcoord = aTexcoord;
    gl_Position = uProjection*uView*worldPos;
}
