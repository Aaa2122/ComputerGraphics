#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <windows.h>
#include <wincodec.h>

#include "tiny_obj_loader.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "GLShader.h"

const float kPi = 3.14159265358979323846f;

struct Vec3 {
    float x, y, z;
};

struct Mat4 {
    float m[16];
};

struct Mat3 {
    float m[9];
};

Vec3 Sub(const Vec3& a, const Vec3& b)
{
    return { a.x-b.x, a.y-b.y, a.z-b.z };
}

Vec3 Cross(const Vec3& a, const Vec3& b)
{
    return {
        a.y*b.z-a.z*b.y,
        a.z*b.x-a.x*b.z,
        a.x*b.y-a.y*b.x
    };
}

float Dot(const Vec3& a, const Vec3& b)
{
    return a.x*b.x+a.y*b.y+a.z*b.z;
}

Vec3 Normalize(const Vec3& v)
{
    float len = sqrtf(Dot(v, v));
    if (len <= 1e-8f) {
        return { 0.0f, 0.0f, 0.0f };
    }
    return { v.x/len, v.y/len, v.z/len };
}

Mat4 Identity()
{
    Mat4 r = {};
    r.m[0] = 1.0f; r.m[5] = 1.0f; r.m[10] = 1.0f; r.m[15] = 1.0f;
    return r;
}

Mat4 Multiply(const Mat4& a, const Mat4& b)
{
    Mat4 r = {};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a.m[k*4+row]*b.m[col*4+k];
            }
            r.m[col*4+row]=sum;
        }
    }
    return r;
}

Mat4 Translation(float x, float y, float z)
{
    Mat4 r = Identity();
    r.m[12] = x; r.m[13] = y; r.m[14] = z;
    return r;
}

Mat4 Scale(float sx, float sy, float sz)
{
    Mat4 r = {};
    r.m[0] = sx; r.m[5] = sy; r.m[10] = sz; r.m[15] = 1.0f;
    return r;
}

Mat4 RotationX(float angle)
{
    Mat4 r = Identity();
    float c = cosf(angle), s = sinf(angle);
    r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c;
    return r;
}

Mat4 RotationY(float angle)
{
    Mat4 r = Identity();
    float c = cosf(angle), s = sinf(angle);
    r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c;
    return r;
}

Mat4 RotationZ(float angle)
{
    Mat4 r = Identity();
    float c = cosf(angle), s = sinf(angle);
    r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c;
    return r;
}

Mat4 Perspective(float fovyRadians, float aspect, float nearPlane, float farPlane)
{
    Mat4 r = {};
    float f = 1.0f/tanf(fovyRadians*0.5f);
    r.m[0] = f/aspect;
    r.m[5] = f;
    r.m[10] = (farPlane+nearPlane)/(nearPlane-farPlane);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f*farPlane*nearPlane)/(nearPlane-farPlane);
    return r;
}

Mat4 LookAt(Vec3 eye, Vec3 target, Vec3 upWorld)
{
    Vec3 dir = Sub(eye, target);
    if (Dot(dir, dir) < 1e-8f) {
        return Identity();
    }

    Vec3 forward = Normalize(dir);
    Vec3 right = Normalize(Cross(upWorld, forward));
    Vec3 up = Cross(forward, right);

    Mat4 V;
    V.m[0]=right.x; V.m[1]=up.x; V.m[2]=forward.x; V.m[3]=0.0f;
    V.m[4]=right.y; V.m[5]=up.y; V.m[6]=forward.y; V.m[7]=0.0f;
    V.m[8]=right.z; V.m[9]=up.z; V.m[10]=forward.z; V.m[11]=0.0f;
    V.m[12] = -Dot(right, eye);
    V.m[13] = -Dot(up, eye);
    V.m[14] = -Dot(forward, eye);
    V.m[15] = 1.0f;
    return V;
}

Mat4 BuildWorld(Vec3 translation, const Mat4& rotation, Vec3 scale)
{
    Mat4 S = Scale(scale.x, scale.y, scale.z);
    Mat4 T = Translation(translation.x, translation.y, translation.z);
    return Multiply(T, Multiply(rotation, S));
}

Mat3 Mat3FromMat4(const Mat4& M)
{
    Mat3 R;
    R.m[0]=M.m[0]; R.m[1]=M.m[1]; R.m[2]=M.m[2];
    R.m[3]=M.m[4]; R.m[4]=M.m[5]; R.m[5]=M.m[6];
    R.m[6]=M.m[8]; R.m[7]=M.m[9]; R.m[8]=M.m[10];
    return R;
}

Mat3 Mat3Transpose(const Mat3& M)
{
    Mat3 R;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            R.m[c*3+r]=M.m[r*3+c];
    return R;
}

Mat3 Mat3Inverse(const Mat3& M)
{
    float a=M.m[0], b=M.m[3], c=M.m[6];
    float d=M.m[1], e=M.m[4], f=M.m[7];
    float g=M.m[2], h=M.m[5], i=M.m[8];

    float A = e*i-f*h;
    float B = -(d*i-f*g);
    float C = d*h-e*g;
    float D = -(b*i-c*h);
    float E = a*i-c*g;
    float F = -(a*h-b*g);
    float G = b*f-c*e;
    float H = -(a*f-c*d);
    float I = a*e-b*d;

    float det = a*A+b*B+c*C;
    if (fabsf(det) < 1e-8f) {
        Mat3 Id = {{1,0,0, 0,1,0, 0,0,1}};
        return Id;
    }
    float invDet = 1.0f/det;

    Mat3 R;
    R.m[0]=A*invDet; R.m[3]=D*invDet; R.m[6]=G*invDet;
    R.m[1]=B*invDet; R.m[4]=E*invDet; R.m[7]=H*invDet;
    R.m[2]=C*invDet; R.m[5]=F*invDet; R.m[8]=I*invDet;
    return R;
}

Mat3 BuildNormalMatrix(const Mat4& world)
{
    return Mat3Transpose(Mat3Inverse(Mat3FromMat4(world)));
}

struct OrbitCamera {
    float radius = 12.0f;
    float phi = 0.6f;
    float theta = 0.35f;
    Vec3 target = { 0.0f, 0.0f, 0.0f };
    float minRadius = 2.0f;
    float maxRadius = 60.0f;
    float zoomSpeed = 1.1f;
    float rotateSpeed = 0.005f;
    double lastMouseX = 0.0;
    double lastMouseY = 0.0;
    bool isDragging = false;
};

OrbitCamera g_Camera;

Vec3 OrbitCameraPosition(const OrbitCamera& cam)
{
    float cosTheta=cosf(cam.theta);
    return {
        cam.target.x+cam.radius*cosTheta*cosf(cam.phi),
        cam.target.y+cam.radius*sinf(cam.theta),
        cam.target.z+cam.radius*cosTheta*sinf(cam.phi)
    };
}

Mat4 OrbitCameraGetViewMatrix(const OrbitCamera& cam)
{
    return LookAt(OrbitCameraPosition(cam), cam.target, { 0.0f, 1.0f, 0.0f });
}

void MouseButtonCallback(GLFWwindow* win, int button, int action, int)
{
    if (ImGui::GetIO().WantCaptureMouse) return;
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    if (action == GLFW_PRESS) {
        g_Camera.isDragging = true;
        glfwGetCursorPos(win, &g_Camera.lastMouseX, &g_Camera.lastMouseY);
    } else if (action == GLFW_RELEASE) {
        g_Camera.isDragging = false;
    }
}

void CursorPosCallback(GLFWwindow*, double xpos, double ypos)
{
    if (!g_Camera.isDragging) return;
    float dx = (float)(xpos-g_Camera.lastMouseX);
    float dy = (float)(ypos-g_Camera.lastMouseY);
    g_Camera.phi -= dx*g_Camera.rotateSpeed;
    g_Camera.theta -= dy*g_Camera.rotateSpeed;

    // theta = +/-PI/2 ferait degenerer LookAt
    const float kThetaMax = kPi*0.5f-0.01f;
    if (g_Camera.theta > kThetaMax) g_Camera.theta=kThetaMax;
    if (g_Camera.theta < -kThetaMax) g_Camera.theta=-kThetaMax;
    while (g_Camera.phi > kPi) g_Camera.phi -= 2.0f*kPi;
    while (g_Camera.phi < -kPi) g_Camera.phi += 2.0f*kPi;

    g_Camera.lastMouseX = xpos;
    g_Camera.lastMouseY = ypos;
}

void ScrollCallback(GLFWwindow*, double, double yoffset)
{
    if (ImGui::GetIO().WantCaptureMouse) return;
    if (yoffset > 0.0) g_Camera.radius /= g_Camera.zoomSpeed;
    else if (yoffset < 0.0) g_Camera.radius *= g_Camera.zoomSpeed;

    if (g_Camera.radius < g_Camera.minRadius) g_Camera.radius = g_Camera.minRadius;
    if (g_Camera.radius > g_Camera.maxRadius) g_Camera.radius = g_Camera.maxRadius;
}

std::string FindPath(const std::string& relative)
{
    FILE* f = fopen(relative.c_str(), "rb");
    if (f) {
        fclose(f);
        return relative;
    }
    return "../"+relative;
}

struct Material {
    Vec3 ambient = { 0.1f, 0.1f, 0.1f };
    Vec3 diffuse = { 0.8f, 0.8f, 0.8f };
    Vec3 specular = { 0.0f, 0.0f, 0.0f };
    float shininess = 32.0f;
    GLuint diffuseTexture = 0;
};

// PPM ascii (P3) ou binaire (P6)
GLuint LoadTexturePPM(const std::string& path)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) {
        std::printf("Texture introuvable : %s\n", path.c_str());
        return 0;
    }

    char magic[3] = {0};
    fscanf(f, "%2s", magic);

    auto nextInt = [&]() {
        int c, value = 0;
        do {
            c = fgetc(f);
            if (c == '#') { while (c != '\n' && c != EOF) c = fgetc(f); }
        } while (c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '#');
        while (c >= '0' && c <= '9') {
            value = value*10+(c-'0');
            c = fgetc(f);
        }
        return value;
    };

    int w = nextInt();
    int h = nextInt();
    nextInt(); // valeur max

    std::vector<unsigned char> pixels((size_t)w*h*3);
    if (magic[1] == '6') {
        fread(pixels.data(), 1, pixels.size(), f);
    } else {
        for (size_t i = 0; i < pixels.size(); ++i) {
            pixels[i] = (unsigned char)nextInt();
        }
    }
    fclose(f);

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    std::printf("Texture chargee : %s (%dx%d)\n", path.c_str(), w, h);
    return texture;
}

// decode jpg/png en RGBA via Windows Imaging Component
std::vector<unsigned char> LoadImageRGBA(const std::string& path, int* outW, int* outH)
{
    std::vector<unsigned char> pixels;
    std::wstring wpath(path.begin(), path.end());

    IWICImagingFactory* factory = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;

    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory)))) {
        return pixels;
    }

    if (SUCCEEDED(factory->CreateDecoderFromFilename(wpath.c_str(), nullptr, GENERIC_READ,
                                                     WICDecodeMetadataCacheOnDemand, &decoder))
        && SUCCEEDED(decoder->GetFrame(0, &frame))
        && SUCCEEDED(factory->CreateFormatConverter(&converter))
        && SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA,
                                           WICBitmapDitherTypeNone, nullptr, 0.0,
                                           WICBitmapPaletteTypeCustom))) {
        UINT w = 0, h = 0;
        converter->GetSize(&w, &h);
        pixels.resize((size_t)w*h*4);
        converter->CopyPixels(nullptr, w*4, (UINT)pixels.size(), pixels.data());
        *outW = (int)w;
        *outH = (int)h;
    } else {
        std::printf("Echec du decodage de %s\n", path.c_str());
    }

    if (converter) converter->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (factory) factory->Release();
    return pixels;
}

GLuint LoadCubemap(const std::string facePaths[6])
{
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    for (int i = 0; i < 6; ++i) {
        int w = 0, h = 0;
        std::vector<unsigned char> pixels = LoadImageRGBA(FindPath(facePaths[i]), &w, &h);
        if (pixels.empty()) {
            glDeleteTextures(1, &texture);
            return 0;
        }
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+i, 0, GL_RGBA8, w, h, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    return texture;
}

GLuint CreateSkyboxVAO(GLuint* outVBO)
{
    const float v[] = {
        -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f,
        -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f,
        -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f,
         1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
         1.0f, 1.0f, 1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
         1.0f, 1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f,
        -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 1.0f,
         1.0f, 1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f,
    };

    GLuint vao = 0, vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3*sizeof(float), nullptr);
    glBindVertexArray(0);

    *outVBO = vbo;
    return vao;
}

struct SubMesh {
    GLint first;
    GLsizei count;
    int materialId;
};

struct Mesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    std::vector<SubMesh> parts;
    std::vector<Material> materials;
};

// reconstruit des vertices [pos, normale, uv] a partir des triplets d'indices OBJ
Mesh LoadMesh(const std::string& objPath)
{
    Mesh mesh;

    std::string path = FindPath(objPath);
    std::string baseDir = path.substr(0, path.find_last_of('/')+1);

    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> mats;
    std::string warn, err;

    bool ok = tinyobj::LoadObj(&attrib, &shapes, &mats, &warn, &err,
                               path.c_str(), baseDir.c_str(), true);
    if (!warn.empty()) std::printf("tinyobj warn: %s\n", warn.c_str());
    if (!err.empty()) std::printf("tinyobj err: %s\n", err.c_str());
    if (!ok) {
        std::printf("Echec du chargement de %s\n", path.c_str());
        return mesh;
    }

    for (const auto& m : mats) {
        Material mat;
        mat.ambient = { m.ambient[0], m.ambient[1], m.ambient[2] };
        mat.diffuse = { m.diffuse[0], m.diffuse[1], m.diffuse[2] };
        mat.specular = { m.specular[0], m.specular[1], m.specular[2] };
        mat.shininess = m.shininess;
        if (!m.diffuse_texname.empty()) {
            mat.diffuseTexture = LoadTexturePPM(baseDir+m.diffuse_texname);
        }
        mesh.materials.push_back(mat);
    }
    if (mesh.materials.empty()) {
        mesh.materials.push_back(Material{});
    }

    std::vector<std::vector<float>> buckets(mesh.materials.size());

    for (const auto& shape : shapes) {
        size_t indexOffset = 0;
        for (size_t face = 0; face < shape.mesh.num_face_vertices.size(); ++face) {
            int matId = shape.mesh.material_ids[face];
            if (matId < 0 || matId >= (int)mesh.materials.size()) matId = 0;
            std::vector<float>& dst = buckets[matId];

            for (int v = 0; v < 3; ++v) {
                tinyobj::index_t idx = shape.mesh.indices[indexOffset+v];

                dst.push_back(attrib.vertices[3*idx.vertex_index+0]);
                dst.push_back(attrib.vertices[3*idx.vertex_index+1]);
                dst.push_back(attrib.vertices[3*idx.vertex_index+2]);

                if (idx.normal_index >= 0) {
                    dst.push_back(attrib.normals[3*idx.normal_index+0]);
                    dst.push_back(attrib.normals[3*idx.normal_index+1]);
                    dst.push_back(attrib.normals[3*idx.normal_index+2]);
                } else {
                    dst.push_back(0.0f);
                    dst.push_back(1.0f);
                    dst.push_back(0.0f);
                }

                if (idx.texcoord_index >= 0) {
                    dst.push_back(attrib.texcoords[2*idx.texcoord_index+0]);
                    dst.push_back(attrib.texcoords[2*idx.texcoord_index+1]);
                } else {
                    dst.push_back(0.0f);
                    dst.push_back(0.0f);
                }
            }
            indexOffset += 3;
        }
    }

    std::vector<float> vertexData;
    for (size_t i = 0; i < buckets.size(); ++i) {
        if (buckets[i].empty()) continue;
        SubMesh part;
        part.first = (GLint)(vertexData.size()/8);
        part.count = (GLsizei)(buckets[i].size()/8);
        part.materialId = (int)i;
        mesh.parts.push_back(part);
        vertexData.insert(vertexData.end(), buckets[i].begin(), buckets[i].end());
    }

    glGenVertexArrays(1, &mesh.vao);
    glBindVertexArray(mesh.vao);

    glGenBuffers(1, &mesh.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float)*vertexData.size(), vertexData.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(6*sizeof(float)));

    glBindVertexArray(0);

    std::printf("%s : %zu materiaux, %zu submesh(es)\n", path.c_str(),
                mesh.materials.size(), mesh.parts.size());
    return mesh;
}

void DestroyMesh(Mesh& mesh)
{
    glDeleteBuffers(1, &mesh.vbo);
    glDeleteVertexArrays(1, &mesh.vao);
}

bool SaveScreenshotBMP(const char* path, int w, int h)
{
    std::vector<unsigned char> pixels((size_t)w*h*3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    FILE* f = fopen(path, "wb");
    if (!f) return false;

    int rowSize = (w*3+3) & ~3;
    unsigned int dataSize = (unsigned int)rowSize*h;
    unsigned int fileSize = 54+dataSize;

    unsigned char header[54] = {0};
    header[0] = 'B'; header[1] = 'M';
    header[2] = (unsigned char)(fileSize);
    header[3] = (unsigned char)(fileSize >> 8);
    header[4] = (unsigned char)(fileSize >> 16);
    header[5] = (unsigned char)(fileSize >> 24);
    header[10] = 54;
    header[14] = 40;
    header[18] = (unsigned char)(w);
    header[19] = (unsigned char)(w >> 8);
    header[20] = (unsigned char)(w >> 16);
    header[21] = (unsigned char)(w >> 24);
    header[22] = (unsigned char)(h);
    header[23] = (unsigned char)(h >> 8);
    header[24] = (unsigned char)(h >> 16);
    header[25] = (unsigned char)(h >> 24);
    header[26] = 1;
    header[28] = 24;
    fwrite(header, 1, 54, f);

    // BMP attend du BGR, lignes de bas en haut comme glReadPixels
    std::vector<unsigned char> row(rowSize, 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            row[x*3+0] = pixels[((size_t)y*w+x)*3+2];
            row[x*3+1] = pixels[((size_t)y*w+x)*3+1];
            row[x*3+2] = pixels[((size_t)y*w+x)*3+0];
        }
        fwrite(row.data(), 1, rowSize, f);
    }
    fclose(f);
    std::printf("Capture enregistree : %s\n", path);
    return true;
}

struct SceneObject {
    const Mesh* mesh;
    Vec3 translation;
    Vec3 rotationSpeed;
    Vec3 scale;
};

GLuint CreateComputeProgram(const std::string& path)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) {
        std::printf("Compute shader introuvable : %s\n", path.c_str());
        return 0;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::string source((size_t)size, '\0');
    fread(&source[0], 1, (size_t)size, f);
    fclose(f);

    const char* src = source.c_str();
    GLuint shader = glCreateShader(GL_COMPUTE_SHADER);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::printf("Erreur compute shader : %s\n", log);
        glDeleteShader(shader);
        return 0;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, shader);
    glLinkProgram(program);
    glDeleteShader(shader);
    return program;
}

// texture generee sur GPU par le compute shader
GLuint GenerateProceduralTexture(int size)
{
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, size, size);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    GLuint program = CreateComputeProgram(FindPath("shaders/procedural.comp"));
    if (!program) {
        return texture;
    }

    glUseProgram(program);
    glBindImageTexture(0, texture, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
    glDispatchCompute(size/16, size/16, 1);
    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);

    glUseProgram(0);
    glDeleteProgram(program);
    glBindTexture(GL_TEXTURE_2D, 0);
    std::printf("Texture procedurale generee par compute shader (%dx%d)\n", size, size);
    return texture;
}

float RandRange(float a, float b)
{
    return a+(b-a)*((float)rand()/(float)RAND_MAX);
}

// VBO d'attributs par instance : couleur (loc 3)+world matrix (loc 4 a 7)
GLuint CreateInstanceBuffer(const Mesh& mesh, int count)
{
    std::vector<float> data;
    data.reserve((size_t)count*19);

    srand(42);
    for (int i = 0; i < count; ++i) {
        float angle = RandRange(0.0f, 2.0f*kPi);
        float radius = RandRange(6.5f, 11.0f);
        float scale = RandRange(0.25f, 0.7f);
        Vec3 pos = { radius*cosf(angle), RandRange(-1.0f, 2.5f), radius*sinf(angle) };
        Mat4 world = BuildWorld(pos, RotationY(RandRange(0.0f, 2.0f*kPi)),
                                { scale, scale, scale });

        data.push_back(RandRange(0.4f, 1.0f));
        data.push_back(RandRange(0.4f, 1.0f));
        data.push_back(RandRange(0.4f, 1.0f));
        for (int k = 0; k < 16; ++k) {
            data.push_back(world.m[k]);
        }
    }

    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float)*data.size(), data.data(), GL_STATIC_DRAW);

    GLsizei stride = 19*sizeof(float);
    glBindVertexArray(mesh.vao);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glVertexAttribDivisor(3, 1);
    for (int col = 0; col < 4; ++col) {
        glEnableVertexAttribArray(4+col);
        glVertexAttribPointer(4+col, 4, GL_FLOAT, GL_FALSE, stride,
                              (void*)((3+col*4)*sizeof(float)));
        glVertexAttribDivisor(4+col, 1);
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return vbo;
}

struct Framebuffer {
    GLuint fbo = 0;
    GLuint colorTexture = 0;
    GLuint depthTexture = 0;
    int width = 0;
    int height = 0;
};

void CreateFramebuffer(Framebuffer& fb, int w, int h)
{
    if (fb.fbo) {
        glDeleteTextures(1, &fb.colorTexture);
        glDeleteTextures(1, &fb.depthTexture);
        glDeleteFramebuffers(1, &fb.fbo);
    }

    glGenTextures(1, &fb.colorTexture);
    glBindTexture(GL_TEXTURE_2D, fb.colorTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &fb.depthTexture);
    glBindTexture(GL_TEXTURE_2D, fb.depthTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0,
                 GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenFramebuffers(1, &fb.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fb.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fb.colorTexture, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, fb.depthTexture, 0);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::printf("Erreur : FBO incomplet\n");
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    fb.width = w;
    fb.height = h;
}

int g_PostMode = 0;
bool g_ShowInstances = false;

void KeyCallback(GLFWwindow*, int key, int, int action, int)
{
    if (action != GLFW_PRESS) return;
    if (key >= GLFW_KEY_1 && key <= GLFW_KEY_4) {
        g_PostMode = key-GLFW_KEY_1;
    }
    if (key == GLFW_KEY_I) {
        g_ShowInstances = !g_ShowInstances;
    }
}

int main()
{
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    if (!glfwInit()) {
        std::printf("Erreur : glfwInit a echoue\n");
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "OpenGL Scene Renderer", nullptr, nullptr);
    if (!window) {
        std::printf("Erreur : creation de la fenetre impossible (OpenGL 4.3 requis)\n");
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    glfwSetMouseButtonCallback(window, MouseButtonCallback);
    glfwSetCursorPosCallback(window, CursorPosCallback);
    glfwSetScrollCallback(window, ScrollCallback);
    glfwSetKeyCallback(window, KeyCallback);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::printf("Erreur : glewInit a echoue\n");
        glfwTerminate();
        return -1;
    }

    std::printf("OpenGL : %s\n", glGetString(GL_VERSION));
    std::printf("GPU : %s\n", glGetString(GL_RENDERER));

    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 430");

    GLShader sceneShader;
    sceneShader.LoadVertexShader(FindPath("shaders/scene.vert").c_str());
    sceneShader.LoadFragmentShader(FindPath("shaders/scene.frag").c_str());
    if (!sceneShader.Create()) {
        std::printf("Erreur : creation du shader scene\n");
        glfwTerminate();
        return -1;
    }
    GLuint program = sceneShader.GetProgram();

    GLShader skyboxShader;
    skyboxShader.LoadVertexShader(FindPath("shaders/skybox.vert").c_str());
    skyboxShader.LoadFragmentShader(FindPath("shaders/skybox.frag").c_str());
    if (!skyboxShader.Create()) {
        std::printf("Erreur : creation du shader skybox\n");
        glfwTerminate();
        return -1;
    }

    const std::string skyboxFaces[6] = {
        "assets/skybox/pisa_posx.jpg", "assets/skybox/pisa_negx.jpg",
        "assets/skybox/pisa_posy.jpg", "assets/skybox/pisa_negy.jpg",
        "assets/skybox/pisa_posz.jpg", "assets/skybox/pisa_negz.jpg",
    };
    GLuint cubemap = LoadCubemap(skyboxFaces);

    GLuint skyboxVBO = 0;
    GLuint skyboxVAO = CreateSkyboxVAO(&skyboxVBO);

    GLShader screenShader;
    screenShader.LoadVertexShader(FindPath("shaders/screen.vert").c_str());
    screenShader.LoadFragmentShader(FindPath("shaders/screen.frag").c_str());
    if (!screenShader.Create()) {
        std::printf("Erreur : creation du shader screen\n");
        glfwTerminate();
        return -1;
    }

    const float quadVertices[] = { -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f };
    GLuint quadVAO = 0, quadVBO = 0;
    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2*sizeof(float), nullptr);
    glBindVertexArray(0);

    Framebuffer sceneFB;
    CreateFramebuffer(sceneFB, 1280, 720);

    GLShader instancedShader;
    instancedShader.LoadVertexShader(FindPath("shaders/instanced.vert").c_str());
    instancedShader.LoadFragmentShader(FindPath("shaders/instanced.frag").c_str());
    if (!instancedShader.Create()) {
        std::printf("Erreur : creation du shader instanced\n");
        glfwTerminate();
        return -1;
    }
    GLuint instProgram = instancedShader.GetProgram();

    Mesh groundMesh = LoadMesh("assets/models/ground.obj");
    Mesh dragonMesh = LoadMesh("assets/models/dragon.obj");
    Mesh cubeMesh = LoadMesh("assets/models/cube.obj");
    Mesh crystalMesh = LoadMesh("assets/models/crystal.obj");

    const int kInstanceCount = 120;
    GLuint instanceVBO = CreateInstanceBuffer(crystalMesh, kInstanceCount);

    // la texture procedurale remplace le checker.ppm sur le cube
    GLuint proceduralTexture = GenerateProceduralTexture(256);
    if (!cubeMesh.materials.empty()) {
        cubeMesh.materials[0].diffuseTexture = proceduralTexture;
    }

    GLuint cameraUBO = 0;
    glGenBuffers(1, &cameraUBO);
    glBindBuffer(GL_UNIFORM_BUFFER, cameraUBO);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(float)*32, nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, cameraUBO);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);

    GLint locWorld = glGetUniformLocation(program, "uWorld");
    GLint locNormal = glGetUniformLocation(program, "uNormalMatrix");
    GLint locAmbient = glGetUniformLocation(program, "uAmbient");
    GLint locDiffuse = glGetUniformLocation(program, "uDiffuse");
    GLint locSpecular = glGetUniformLocation(program, "uSpecular");
    GLint locShininess = glGetUniformLocation(program, "uShininess");
    GLint locHasTex = glGetUniformLocation(program, "uHasDiffuseTexture");
    GLint locTex = glGetUniformLocation(program, "uDiffuseTexture");
    GLint locLightPos = glGetUniformLocation(program, "uLightPosition");
    GLint locLightCol = glGetUniformLocation(program, "uLightColor");
    GLint locCamPos = glGetUniformLocation(program, "uCameraPosition");
    GLint locSky = glGetUniformLocation(program, "uSkyColor");
    GLint locGround = glGetUniformLocation(program, "uGroundColor");
    GLint locEnvMap = glGetUniformLocation(program, "uEnvMap");
    GLint locF0 = glGetUniformLocation(program, "uFresnelF0");
    GLint locRim = glGetUniformLocation(program, "uRimStrength");

    GLint ilocAmbient = glGetUniformLocation(instProgram, "uAmbient");
    GLint ilocDiffuse = glGetUniformLocation(instProgram, "uDiffuse");
    GLint ilocSpecular = glGetUniformLocation(instProgram, "uSpecular");
    GLint ilocShininess = glGetUniformLocation(instProgram, "uShininess");
    GLint ilocLightPos = glGetUniformLocation(instProgram, "uLightPosition");
    GLint ilocLightCol = glGetUniformLocation(instProgram, "uLightColor");
    GLint ilocCamPos = glGetUniformLocation(instProgram, "uCameraPosition");
    GLint ilocSky = glGetUniformLocation(instProgram, "uSkyColor");
    GLint ilocGround = glGetUniformLocation(instProgram, "uGroundColor");
    GLint ilocEnvMap = glGetUniformLocation(instProgram, "uEnvMap");
    GLint ilocF0 = glGetUniformLocation(instProgram, "uFresnelF0");
    GLint ilocRim = glGetUniformLocation(instProgram, "uRimStrength");

    Vec3 lightPosition = { 5.0f, 7.0f, 4.0f };
    Vec3 lightColor = { 1.0f, 0.96f, 0.88f };
    Vec3 skyColor = { 0.55f, 0.70f, 0.95f };
    Vec3 groundColor = { 0.30f, 0.24f, 0.16f };
    float fresnelF0 = 0.3f;
    float rimStrength = 0.5f;

    const SceneObject objects[] = {
        { &groundMesh, { 0.0f, -2.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 8.0f, 0.2f, 8.0f } },
        { &dragonMesh, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.4f, 0.0f }, { 0.35f, 0.35f, 0.35f } },
        { &cubeMesh, { 3.5f, 0.0f, 1.5f }, { 0.3f, 0.8f, 0.0f }, { 1.0f, 1.0f, 1.0f } },
        { &crystalMesh, { -3.5f, -0.3f, 1.5f }, { 0.0f, 0.7f, 0.0f }, { 1.0f, 1.5f, 1.0f } },
    };
    const int objectCount = (int)(sizeof(objects)/sizeof(objects[0]));

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    bool paused = false;
    float animTime = 0.0f;
    double lastTime = glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = (float)(now-lastTime);
        lastTime = now;
        if (!paused) animTime += dt;

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Settings");
        ImGui::Text("%.1f FPS", ImGui::GetIO().Framerate);
        ImGui::Separator();
        ImGui::SliderFloat3("Light position", &lightPosition.x, -15.0f, 15.0f);
        ImGui::ColorEdit3("Light color", &lightColor.x);
        ImGui::ColorEdit3("Sky color", &skyColor.x);
        ImGui::ColorEdit3("Ground color", &groundColor.x);
        ImGui::Separator();
        ImGui::SliderFloat("Fresnel F0", &fresnelF0, 0.0f, 1.0f);
        ImGui::SliderFloat("Back-light", &rimStrength, 0.0f, 3.0f);
        ImGui::Separator();
        const char* postModes[] = { "None", "Luminance", "Sepia", "Black and white" };
        ImGui::Combo("Post-processing", &g_PostMode, postModes, 4);
        ImGui::Checkbox("Instanced crystals", &g_ShowInstances);
        ImGui::Checkbox("Pause animation", &paused);
        ImGui::End();

        int width = 0, height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width != sceneFB.width || height != sceneFB.height) {
            CreateFramebuffer(sceneFB, width, height);
        }

        // passe 1 : rendu de la scene dans le FBO, en lineaire
        glBindFramebuffer(GL_FRAMEBUFFER, sceneFB.fbo);
        glViewport(0, 0, width, height);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glClearColor(0.01f, 0.01f, 0.02f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float time = animTime;

        Mat4 view = OrbitCameraGetViewMatrix(g_Camera);
        float aspect = (float)width/(float)((height > 0) ? height : 1);
        Mat4 projection = Perspective(60.0f*kPi/180.0f, aspect, 0.1f, 100.0f);

        glBindBuffer(GL_UNIFORM_BUFFER, cameraUBO);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(float)*16, view.m);
        glBufferSubData(GL_UNIFORM_BUFFER, sizeof(float)*16, sizeof(float)*16, projection.m);
        glBindBuffer(GL_UNIFORM_BUFFER, 0);

        glUseProgram(program);

        Vec3 camPos = OrbitCameraPosition(g_Camera);
        glUniform3f(locLightPos, lightPosition.x, lightPosition.y, lightPosition.z);
        glUniform3f(locLightCol, lightColor.x, lightColor.y, lightColor.z);
        glUniform3f(locCamPos, camPos.x, camPos.y, camPos.z);
        glUniform3f(locSky, skyColor.x, skyColor.y, skyColor.z);
        glUniform3f(locGround, groundColor.x, groundColor.y, groundColor.z);
        glUniform1f(locF0, fresnelF0);
        glUniform1f(locRim, rimStrength);
        glUniform1i(locTex, 0);
        glUniform1i(locEnvMap, 1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubemap);

        for (int i = 0; i < objectCount; ++i) {
            const SceneObject& obj = objects[i];

            Mat4 rotation = Multiply(RotationZ(time*obj.rotationSpeed.z),
                            Multiply(RotationX(time*obj.rotationSpeed.x),
                                     RotationY(time*obj.rotationSpeed.y)));
            Mat4 world = BuildWorld(obj.translation, rotation, obj.scale);
            Mat3 normalMatrix = BuildNormalMatrix(world);

            glUniformMatrix4fv(locWorld, 1, GL_FALSE, world.m);
            glUniformMatrix3fv(locNormal, 1, GL_FALSE, normalMatrix.m);

            glBindVertexArray(obj.mesh->vao);
            for (const SubMesh& part : obj.mesh->parts) {
                const Material& mat = obj.mesh->materials[part.materialId];
                glUniform3f(locAmbient, mat.ambient.x, mat.ambient.y, mat.ambient.z);
                glUniform3f(locDiffuse, mat.diffuse.x, mat.diffuse.y, mat.diffuse.z);
                glUniform3f(locSpecular, mat.specular.x, mat.specular.y, mat.specular.z);
                glUniform1f(locShininess, mat.shininess);
                glUniform1i(locHasTex, mat.diffuseTexture != 0);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, mat.diffuseTexture);
                glDrawArrays(GL_TRIANGLES, part.first, part.count);
            }
        }

        glBindVertexArray(0);

        // cristaux instancies : un seul draw call par materiau pour 120 instances
        if (g_ShowInstances) {
            glUseProgram(instProgram);
            glUniform3f(ilocLightPos, lightPosition.x, lightPosition.y, lightPosition.z);
            glUniform3f(ilocLightCol, lightColor.x, lightColor.y, lightColor.z);
            glUniform3f(ilocCamPos, camPos.x, camPos.y, camPos.z);
            glUniform3f(ilocSky, skyColor.x, skyColor.y, skyColor.z);
            glUniform3f(ilocGround, groundColor.x, groundColor.y, groundColor.z);
            glUniform1f(ilocF0, fresnelF0);
            glUniform1f(ilocRim, rimStrength);
            glUniform1i(ilocEnvMap, 1);

            glBindVertexArray(crystalMesh.vao);
            for (const SubMesh& part : crystalMesh.parts) {
                const Material& mat = crystalMesh.materials[part.materialId];
                glUniform3f(ilocAmbient, mat.ambient.x, mat.ambient.y, mat.ambient.z);
                glUniform3f(ilocDiffuse, mat.diffuse.x, mat.diffuse.y, mat.diffuse.z);
                glUniform3f(ilocSpecular, mat.specular.x, mat.specular.y, mat.specular.z);
                glUniform1f(ilocShininess, mat.shininess);
                glDrawArraysInstanced(GL_TRIANGLES, part.first, part.count, kInstanceCount);
            }
            glBindVertexArray(0);
        }

        // skybox en dernier, profondeur a 1.0 (xyww) donc LEQUAL obligatoire
        glDepthFunc(GL_LEQUAL);
        glDisable(GL_CULL_FACE);
        glUseProgram(skyboxShader.GetProgram());
        glUniform1i(glGetUniformLocation(skyboxShader.GetProgram(), "uCubemap"), 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubemap);
        glBindVertexArray(skyboxVAO);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glBindVertexArray(0);
        glEnable(GL_CULL_FACE);
        glDepthFunc(GL_LESS);

        // passe 2 : recopie plein ecran dans le backbuffer avec post-traitement
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(screenShader.GetProgram());
        glUniform1i(glGetUniformLocation(screenShader.GetProgram(), "uSceneTexture"), 0);
        glUniform1i(glGetUniformLocation(screenShader.GetProgram(), "uPostMode"), g_PostMode);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneFB.colorTexture);
        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glBindVertexArray(0);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glDepthMask(GL_TRUE);

        if (glfwGetKey(window, GLFW_KEY_F2) == GLFW_PRESS) {
            SaveScreenshotBMP("capture.bmp", width, height);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glDeleteBuffers(1, &cameraUBO);
    glDeleteTextures(1, &proceduralTexture);
    glDeleteBuffers(1, &instanceVBO);
    instancedShader.Destroy();
    glDeleteFramebuffers(1, &sceneFB.fbo);
    glDeleteTextures(1, &sceneFB.colorTexture);
    glDeleteTextures(1, &sceneFB.depthTexture);
    glDeleteBuffers(1, &quadVBO);
    glDeleteVertexArrays(1, &quadVAO);
    screenShader.Destroy();
    glDeleteBuffers(1, &skyboxVBO);
    glDeleteVertexArrays(1, &skyboxVAO);
    glDeleteTextures(1, &cubemap);
    skyboxShader.Destroy();
    DestroyMesh(crystalMesh);
    DestroyMesh(cubeMesh);
    DestroyMesh(dragonMesh);
    DestroyMesh(groundMesh);
    sceneShader.Destroy();
    glfwTerminate();
    return 0;
}
