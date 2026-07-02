#version 430 core

layout(location = 0) in vec3 aPosition;

layout(std140, binding = 0) uniform CameraData {
    mat4 uView;
    mat4 uProjection;
};

out vec3 vTexCoord;

void main()
{
    vTexCoord = aPosition;
    // vue sans translation pour que la skybox reste a l'infini
    mat4 viewNoTranslation = mat4(mat3(uView));
    vec4 clipPosition = uProjection*viewNoTranslation*vec4(aPosition, 1.0);
    gl_Position = clipPosition.xyww;
}
