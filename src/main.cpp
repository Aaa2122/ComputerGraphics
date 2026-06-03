#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "tiny_obj_loader.h"

namespace fs = std::filesystem;

constexpr float kPi = 3.14159265358979323846f;

struct Vec2 {
    float x;
    float y;
};

struct Vec3 {
    float x;
    float y;
    float z;
};

Vec3 operator+(Vec3 a, Vec3 b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3 operator-(Vec3 a, Vec3 b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 operator*(Vec3 v, float s)
{
    return {v.x * s, v.y * s, v.z * s};
}

Vec3 operator*(Vec3 a, Vec3 b)
{
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}

float dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 cross(Vec3 a, Vec3 b)
{
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

Vec3 normalize(Vec3 v)
{
    const float length = std::sqrt(dot(v, v));
    if (length <= 1e-6f) {
        return {0.0f, 1.0f, 0.0f};
    }
    return v * (1.0f / length);
}

struct Mat4 {
    std::array<float, 16> m{};

    const float* data() const
    {
        return m.data();
    }
};

struct Mat3 {
    std::array<float, 9> m{};

    const float* data() const
    {
        return m.data();
    }
};

Mat4 identity()
{
    Mat4 result{};
    result.m[0] = 1.0f;
    result.m[5] = 1.0f;
    result.m[10] = 1.0f;
    result.m[15] = 1.0f;
    return result;
}

Mat4 operator*(const Mat4& a, const Mat4& b)
{
    Mat4 result{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float value = 0.0f;
            for (int k = 0; k < 4; ++k) {
                value += a.m[k * 4 + row] * b.m[col * 4 + k];
            }
            result.m[col * 4 + row] = value;
        }
    }
    return result;
}

Mat4 translation(Vec3 t)
{
    Mat4 result = identity();
    result.m[12] = t.x;
    result.m[13] = t.y;
    result.m[14] = t.z;
    return result;
}

Mat4 scale(Vec3 s)
{
    Mat4 result{};
    result.m[0] = s.x;
    result.m[5] = s.y;
    result.m[10] = s.z;
    result.m[15] = 1.0f;
    return result;
}

Mat4 rotationX(float angle)
{
    Mat4 result = identity();
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    result.m[5] = c;
    result.m[6] = s;
    result.m[9] = -s;
    result.m[10] = c;
    return result;
}

Mat4 rotationY(float angle)
{
    Mat4 result = identity();
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    result.m[0] = c;
    result.m[2] = -s;
    result.m[8] = s;
    result.m[10] = c;
    return result;
}

Mat4 rotationZ(float angle)
{
    Mat4 result = identity();
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    result.m[0] = c;
    result.m[1] = s;
    result.m[4] = -s;
    result.m[5] = c;
    return result;
}

Mat4 perspective(float fovYRadians, float aspect, float nearPlane, float farPlane)
{
    const float f = 1.0f / std::tan(fovYRadians * 0.5f);

    Mat4 result{};
    result.m[0] = f / aspect;
    result.m[5] = f;
    result.m[10] = (farPlane + nearPlane) / (nearPlane - farPlane);
    result.m[11] = -1.0f;
    result.m[14] = (2.0f * farPlane * nearPlane) / (nearPlane - farPlane);
    return result;
}

Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 upWorld)
{
    const Vec3 forward = normalize(eye - target);
    const Vec3 right = normalize(cross(upWorld, forward));
    const Vec3 up = cross(forward, right);

    Mat4 result = identity();
    result.m[0] = right.x;
    result.m[1] = up.x;
    result.m[2] = forward.x;
    result.m[4] = right.y;
    result.m[5] = up.y;
    result.m[6] = forward.y;
    result.m[8] = right.z;
    result.m[9] = up.z;
    result.m[10] = forward.z;
    result.m[12] = -dot(right, eye);
    result.m[13] = -dot(up, eye);
    result.m[14] = -dot(forward, eye);
    return result;
}

Mat4 buildWorld(Vec3 position, Vec3 rotation, Vec3 objectScale)
{
    const Mat4 r = rotationZ(rotation.z) * rotationY(rotation.y) * rotationX(rotation.x);
    return translation(position) * r * scale(objectScale);
}

Mat3 mat3FromMat4(const Mat4& matrix)
{
    Mat3 result{};
    result.m[0] = matrix.m[0];
    result.m[1] = matrix.m[1];
    result.m[2] = matrix.m[2];
    result.m[3] = matrix.m[4];
    result.m[4] = matrix.m[5];
    result.m[5] = matrix.m[6];
    result.m[6] = matrix.m[8];
    result.m[7] = matrix.m[9];
    result.m[8] = matrix.m[10];
    return result;
}

Mat3 transpose(const Mat3& matrix)
{
    Mat3 result{};
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            result.m[col * 3 + row] = matrix.m[row * 3 + col];
        }
    }
    return result;
}

Mat3 inverse(const Mat3& matrix)
{
    const float a = matrix.m[0];
    const float b = matrix.m[3];
    const float c = matrix.m[6];
    const float d = matrix.m[1];
    const float e = matrix.m[4];
    const float f = matrix.m[7];
    const float g = matrix.m[2];
    const float h = matrix.m[5];
    const float i = matrix.m[8];

    const float coA = e * i - f * h;
    const float coB = -(d * i - f * g);
    const float coC = d * h - e * g;
    const float coD = -(b * i - c * h);
    const float coE = a * i - c * g;
    const float coF = -(a * h - b * g);
    const float coG = b * f - c * e;
    const float coH = -(a * f - c * d);
    const float coI = a * e - b * d;

    const float determinant = a * coA + b * coB + c * coC;
    if (std::fabs(determinant) < 1e-8f) {
        Mat3 fallback{};
        fallback.m[0] = 1.0f;
        fallback.m[4] = 1.0f;
        fallback.m[8] = 1.0f;
        return fallback;
    }

    const float invDet = 1.0f / determinant;
    Mat3 result{};
    result.m[0] = coA * invDet;
    result.m[3] = coD * invDet;
    result.m[6] = coG * invDet;
    result.m[1] = coB * invDet;
    result.m[4] = coE * invDet;
    result.m[7] = coH * invDet;
    result.m[2] = coC * invDet;
    result.m[5] = coF * invDet;
    result.m[8] = coI * invDet;
    return result;
}

Mat3 normalMatrix(const Mat4& world)
{
    return transpose(inverse(mat3FromMat4(world)));
}

std::string pathString(const fs::path& path)
{
    return path.u8string();
}

std::string readTextFile(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Cannot open file: " + pathString(path));
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

fs::path findResource(const fs::path& relativePath)
{
    const std::array<fs::path, 4> candidates = {
        fs::current_path() / relativePath,
        fs::current_path() / ".." / relativePath,
        fs::current_path() / ".." / ".." / relativePath,
        fs::path("Projet") / relativePath,
    };

    for (const fs::path& candidate : candidates) {
        if (fs::exists(candidate)) {
            return fs::weakly_canonical(candidate);
        }
    }

    throw std::runtime_error("Missing resource: " + pathString(relativePath));
}

GLuint compileShader(GLenum type, const fs::path& path)
{
    const std::string source = readTextFile(path);
    const char* sourcePtr = source.c_str();

    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &sourcePtr, nullptr);
    glCompileShader(shader);

    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::string log(static_cast<std::size_t>(std::max(length, 1)), '\0');
        glGetShaderInfoLog(shader, length, nullptr, log.data());
        glDeleteShader(shader);
        throw std::runtime_error("Shader compilation failed for " + pathString(path) + ":\n" + log);
    }

    return shader;
}

GLuint createProgram(const fs::path& vertexPath, const fs::path& fragmentPath)
{
    const GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexPath);
    const GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentPath);

    const GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        GLint length = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        std::string log(static_cast<std::size_t>(std::max(length, 1)), '\0');
        glGetProgramInfoLog(program, length, nullptr, log.data());
        glDeleteProgram(program);
        throw std::runtime_error("Program link failed:\n" + log);
    }

    return program;
}

void setMat4(GLuint program, const char* name, const Mat4& matrix)
{
    glUniformMatrix4fv(glGetUniformLocation(program, name), 1, GL_FALSE, matrix.data());
}

void setMat3(GLuint program, const char* name, const Mat3& matrix)
{
    glUniformMatrix3fv(glGetUniformLocation(program, name), 1, GL_FALSE, matrix.data());
}

void setVec3(GLuint program, const char* name, Vec3 value)
{
    glUniform3f(glGetUniformLocation(program, name), value.x, value.y, value.z);
}

void bindCameraBlock(GLuint program, GLuint binding)
{
    const GLuint blockIndex = glGetUniformBlockIndex(program, "CameraBlock");
    if (blockIndex != GL_INVALID_INDEX) {
        glUniformBlockBinding(program, blockIndex, binding);
    }
}

GLuint createCameraUbo(GLuint binding)
{
    GLuint buffer = 0;
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_UNIFORM_BUFFER, buffer);
    glBufferData(GL_UNIFORM_BUFFER, static_cast<GLsizeiptr>(sizeof(float) * 32), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, binding, buffer);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);
    return buffer;
}

void updateCameraUbo(GLuint buffer, const Mat4& view, const Mat4& projection)
{
    glBindBuffer(GL_UNIFORM_BUFFER, buffer);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, static_cast<GLsizeiptr>(sizeof(float) * 16), view.data());
    glBufferSubData(GL_UNIFORM_BUFFER, static_cast<GLintptr>(sizeof(float) * 16), static_cast<GLsizeiptr>(sizeof(float) * 16), projection.data());
    glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

struct Image {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> pixels;
};

std::string readPpmToken(std::istream& input)
{
    std::string token;
    char ch = '\0';

    while (input.get(ch)) {
        if (std::isspace(static_cast<unsigned char>(ch))) {
            continue;
        }
        if (ch == '#') {
            input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }
        token.push_back(ch);
        break;
    }

    while (input.get(ch)) {
        if (std::isspace(static_cast<unsigned char>(ch))) {
            break;
        }
        if (ch == '#') {
            input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            break;
        }
        token.push_back(ch);
    }

    return token;
}

int readPpmInt(std::istream& input)
{
    const std::string token = readPpmToken(input);
    if (token.empty()) {
        throw std::runtime_error("Invalid PPM file");
    }
    return std::stoi(token);
}

Image loadPpmImage(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Cannot open texture: " + pathString(path));
    }

    const std::string magic = readPpmToken(file);
    if (magic != "P3") {
        throw std::runtime_error("Only ASCII PPM P3 textures are supported: " + pathString(path));
    }

    Image image{};
    image.width = readPpmInt(file);
    image.height = readPpmInt(file);
    const int maxValue = readPpmInt(file);
    if (image.width <= 0 || image.height <= 0 || maxValue <= 0) {
        throw std::runtime_error("Invalid PPM header: " + pathString(path));
    }

    image.pixels.resize(static_cast<std::size_t>(image.width * image.height * 3));
    for (unsigned char& pixel : image.pixels) {
        const int value = std::clamp(readPpmInt(file), 0, maxValue);
        pixel = static_cast<unsigned char>((value * 255) / maxValue);
    }
    return image;
}

GLuint loadTexture2D(const fs::path& path, bool srgb)
{
    const Image image = loadPpmImage(path);

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        srgb ? GL_SRGB8 : GL_RGB8,
        image.width,
        image.height,
        0,
        GL_RGB,
        GL_UNSIGNED_BYTE,
        image.pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return texture;
}

struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 texcoord;
};

struct Material {
    Vec3 ambient;
    Vec3 diffuse;
    Vec3 specular;
    float shininess;
    std::string diffuseTextureName;
    GLuint diffuseTexture = 0;
    bool hasDiffuseTexture = false;
};

struct DrawRange {
    GLint first;
    GLsizei count;
    int materialIndex;
};

struct Mesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLsizei vertexCount = 0;
    std::vector<DrawRange> ranges;
    std::vector<Material> materials;
};

Material defaultMaterial()
{
    return {
        {0.08f, 0.08f, 0.08f},
        {1.0f, 1.0f, 1.0f},
        {0.3f, 0.3f, 0.3f},
        32.0f,
        "",
        0,
        false,
    };
}

Mesh createGpuMesh(const std::vector<Vertex>& vertices, std::vector<DrawRange> ranges, std::vector<Material> materials)
{
    if (vertices.empty()) {
        throw std::runtime_error("Cannot create an empty mesh");
    }
    if (materials.empty()) {
        materials.push_back(defaultMaterial());
    }
    if (ranges.empty()) {
        ranges.push_back({0, static_cast<GLsizei>(vertices.size()), 0});
    }

    Mesh mesh{};
    mesh.vertexCount = static_cast<GLsizei>(vertices.size());
    mesh.ranges = std::move(ranges);
    mesh.materials = std::move(materials);

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);

    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)), vertices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, texcoord)));

    glBindVertexArray(0);
    return mesh;
}

void addQuad(std::vector<Vertex>& vertices, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 normal)
{
    const Vec2 uv0{0.0f, 0.0f};
    const Vec2 uv1{1.0f, 0.0f};
    const Vec2 uv2{1.0f, 1.0f};
    const Vec2 uv3{0.0f, 1.0f};

    vertices.push_back({a, normal, uv0});
    vertices.push_back({b, normal, uv1});
    vertices.push_back({c, normal, uv2});
    vertices.push_back({c, normal, uv2});
    vertices.push_back({d, normal, uv3});
    vertices.push_back({a, normal, uv0});
}

Mesh createCubeMesh()
{
    std::vector<Vertex> vertices;
    vertices.reserve(36);

    const Vec3 p000{-1.0f, -1.0f, -1.0f};
    const Vec3 p001{-1.0f, -1.0f,  1.0f};
    const Vec3 p010{-1.0f,  1.0f, -1.0f};
    const Vec3 p011{-1.0f,  1.0f,  1.0f};
    const Vec3 p100{ 1.0f, -1.0f, -1.0f};
    const Vec3 p101{ 1.0f, -1.0f,  1.0f};
    const Vec3 p110{ 1.0f,  1.0f, -1.0f};
    const Vec3 p111{ 1.0f,  1.0f,  1.0f};

    addQuad(vertices, p001, p101, p111, p011, {0.0f, 0.0f, 1.0f});
    addQuad(vertices, p100, p000, p010, p110, {0.0f, 0.0f, -1.0f});
    addQuad(vertices, p011, p111, p110, p010, {0.0f, 1.0f, 0.0f});
    addQuad(vertices, p000, p100, p101, p001, {0.0f, -1.0f, 0.0f});
    addQuad(vertices, p101, p100, p110, p111, {1.0f, 0.0f, 0.0f});
    addQuad(vertices, p000, p001, p011, p010, {-1.0f, 0.0f, 0.0f});

    std::vector<Material> materials = {defaultMaterial()};
    return createGpuMesh(vertices, {}, materials);
}

Vec3 readTinyVec3(const tinyobj::real_t values[3])
{
    return {
        static_cast<float>(values[0]),
        static_cast<float>(values[1]),
        static_cast<float>(values[2]),
    };
}

Mesh loadObjModel(const fs::path& objPath)
{
    tinyobj::ObjReaderConfig config;
    config.triangulate = true;

    tinyobj::ObjReader reader;
    if (!reader.ParseFromFile(pathString(objPath), config)) {
        throw std::runtime_error("OBJ load failed: " + reader.Error());
    }
    if (!reader.Warning().empty()) {
        std::cerr << "TinyOBJLoader warning: " << reader.Warning() << '\n';
    }

    const tinyobj::attrib_t& attrib = reader.GetAttrib();
    const std::vector<tinyobj::shape_t>& shapes = reader.GetShapes();
    const std::vector<tinyobj::material_t>& tinyMaterials = reader.GetMaterials();

    std::vector<Material> materials;
    if (tinyMaterials.empty()) {
        materials.push_back(defaultMaterial());
    } else {
        materials.reserve(tinyMaterials.size());
        for (const tinyobj::material_t& material : tinyMaterials) {
            materials.push_back({
                readTinyVec3(material.ambient),
                readTinyVec3(material.diffuse),
                readTinyVec3(material.specular),
                std::max(static_cast<float>(material.shininess), 1.0f),
                material.diffuse_texname,
                0,
                false,
            });
        }
    }

    for (Material& material : materials) {
        if (material.diffuseTextureName.empty()) {
            continue;
        }

        const fs::path texturePath = fs::weakly_canonical(objPath.parent_path() / material.diffuseTextureName);
        material.diffuseTexture = loadTexture2D(texturePath, true);
        material.hasDiffuseTexture = true;
    }

    std::vector<Vertex> vertices;
    std::vector<DrawRange> ranges;

    for (const tinyobj::shape_t& shape : shapes) {
        std::size_t indexOffset = 0;
        for (std::size_t faceIndex = 0; faceIndex < shape.mesh.num_face_vertices.size(); ++faceIndex) {
            const int faceVertexCount = shape.mesh.num_face_vertices[faceIndex];
            if (faceVertexCount != 3) {
                indexOffset += static_cast<std::size_t>(faceVertexCount);
                continue;
            }

            int materialIndex = 0;
            if (!shape.mesh.material_ids.empty()) {
                materialIndex = shape.mesh.material_ids[faceIndex];
                if (materialIndex < 0 || materialIndex >= static_cast<int>(materials.size())) {
                    materialIndex = 0;
                }
            }

            std::array<Vertex, 3> face{};
            std::array<bool, 3> hasNormal{};
            for (int v = 0; v < 3; ++v) {
                const tinyobj::index_t index = shape.mesh.indices[indexOffset + static_cast<std::size_t>(v)];
                Vertex vertex{};

                if (index.vertex_index >= 0) {
                    const int base = 3 * index.vertex_index;
                    vertex.position = {
                        attrib.vertices[base + 0],
                        attrib.vertices[base + 1],
                        attrib.vertices[base + 2],
                    };
                }

                if (index.normal_index >= 0) {
                    const int base = 3 * index.normal_index;
                    vertex.normal = {
                        attrib.normals[base + 0],
                        attrib.normals[base + 1],
                        attrib.normals[base + 2],
                    };
                    hasNormal[v] = true;
                }

                if (index.texcoord_index >= 0) {
                    const int base = 2 * index.texcoord_index;
                    vertex.texcoord = {
                        attrib.texcoords[base + 0],
                        attrib.texcoords[base + 1],
                    };
                }

                face[v] = vertex;
            }

            const Vec3 faceNormal = normalize(cross(face[1].position - face[0].position, face[2].position - face[0].position));
            const GLint first = static_cast<GLint>(vertices.size());
            for (int v = 0; v < 3; ++v) {
                if (!hasNormal[v]) {
                    face[v].normal = faceNormal;
                }
                vertices.push_back(face[v]);
            }

            if (ranges.empty() || ranges.back().materialIndex != materialIndex || ranges.back().first + ranges.back().count != first) {
                ranges.push_back({first, 0, materialIndex});
            }
            ranges.back().count += 3;
            indexOffset += 3;
        }
    }

    return createGpuMesh(vertices, ranges, materials);
}

void destroyMesh(Mesh& mesh)
{
    for (Material& material : mesh.materials) {
        if (material.diffuseTexture != 0) {
            glDeleteTextures(1, &material.diffuseTexture);
        }
    }
    glDeleteVertexArrays(1, &mesh.vao);
    glDeleteBuffers(1, &mesh.vbo);
    mesh = {};
}

struct Framebuffer {
    GLuint fbo = 0;
    GLuint colorTexture = 0;
    GLuint depthRenderbuffer = 0;
    int width = 0;
    int height = 0;
};

Framebuffer createFramebuffer(int width, int height)
{
    Framebuffer framebuffer{};
    framebuffer.width = std::max(width, 1);
    framebuffer.height = std::max(height, 1);

    glGenFramebuffers(1, &framebuffer.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.fbo);

    glGenTextures(1, &framebuffer.colorTexture);
    glBindTexture(GL_TEXTURE_2D, framebuffer.colorTexture);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA16F,
        framebuffer.width,
        framebuffer.height,
        0,
        GL_RGBA,
        GL_FLOAT,
        nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, framebuffer.colorTexture, 0);

    glGenRenderbuffers(1, &framebuffer.depthRenderbuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, framebuffer.depthRenderbuffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, framebuffer.width, framebuffer.height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, framebuffer.depthRenderbuffer);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        throw std::runtime_error("Offscreen framebuffer is incomplete");
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return framebuffer;
}

void destroyFramebuffer(Framebuffer& framebuffer)
{
    glDeleteRenderbuffers(1, &framebuffer.depthRenderbuffer);
    glDeleteTextures(1, &framebuffer.colorTexture);
    glDeleteFramebuffers(1, &framebuffer.fbo);
    framebuffer = {};
}

struct ScreenQuad {
    GLuint vao = 0;
    GLuint vbo = 0;
};

ScreenQuad createScreenQuad()
{
    const std::array<float, 24> vertices = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f,
    };

    ScreenQuad quad{};
    glGenVertexArrays(1, &quad.vao);
    glGenBuffers(1, &quad.vbo);

    glBindVertexArray(quad.vao);
    glBindBuffer(GL_ARRAY_BUFFER, quad.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), vertices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
    glBindVertexArray(0);

    return quad;
}

void destroyScreenQuad(ScreenQuad& quad)
{
    glDeleteVertexArrays(1, &quad.vao);
    glDeleteBuffers(1, &quad.vbo);
    quad = {};
}

struct Object {
    Vec3 position;
    Vec3 rotation;
    Vec3 scale;
    Vec3 tint;
};

struct AppState {
    float yaw = 0.7f;
    float pitch = 0.35f;
    float radius = 9.0f;
    int postMode = 0;
    bool dragging = false;
    double lastMouseX = 0.0;
    double lastMouseY = 0.0;
};

Vec3 cameraPosition(const AppState& state)
{
    const float cp = std::cos(state.pitch);
    return {
        state.radius * cp * std::sin(state.yaw),
        state.radius * std::sin(state.pitch),
        state.radius * cp * std::cos(state.yaw),
    };
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int)
{
    if (button != GLFW_MOUSE_BUTTON_LEFT) {
        return;
    }

    auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    state->dragging = action == GLFW_PRESS;
    glfwGetCursorPos(window, &state->lastMouseX, &state->lastMouseY);
}

void cursorPositionCallback(GLFWwindow* window, double x, double y)
{
    auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (!state->dragging) {
        return;
    }

    const double dx = x - state->lastMouseX;
    const double dy = y - state->lastMouseY;
    state->lastMouseX = x;
    state->lastMouseY = y;

    state->yaw += static_cast<float>(dx) * 0.006f;
    state->pitch += static_cast<float>(dy) * 0.006f;
    state->pitch = std::clamp(state->pitch, -1.45f, 1.45f);
}

void scrollCallback(GLFWwindow* window, double, double yOffset)
{
    auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    state->radius = std::clamp(state->radius - static_cast<float>(yOffset) * 0.8f, 3.0f, 25.0f);
}

void keyCallback(GLFWwindow* window, int key, int, int action, int)
{
    if (action != GLFW_PRESS) {
        return;
    }

    auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (key == GLFW_KEY_ESCAPE) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
    } else if (key == GLFW_KEY_R) {
        *state = AppState{};
    } else if (key == GLFW_KEY_P) {
        state->postMode = (state->postMode + 1) % 3;
    }
}

void drawMesh(GLuint program, const Mesh& mesh, const Object& object)
{
    const Mat4 world = buildWorld(object.position, object.rotation, object.scale);

    setMat4(program, "uModel", world);
    setMat3(program, "uNormalMatrix", normalMatrix(world));

    glBindVertexArray(mesh.vao);
    for (const DrawRange& range : mesh.ranges) {
        const Material& material = mesh.materials[static_cast<std::size_t>(range.materialIndex)];
        setVec3(program, "uMaterialAmbient", material.ambient * object.tint);
        setVec3(program, "uMaterialDiffuse", material.diffuse * object.tint);
        setVec3(program, "uMaterialSpecular", material.specular);
        glUniform1f(glGetUniformLocation(program, "uMaterialShininess"), material.shininess);
        glUniform1i(glGetUniformLocation(program, "uHasDiffuseTexture"), material.hasDiffuseTexture ? 1 : 0);

        if (material.hasDiffuseTexture) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, material.diffuseTexture);
        }

        glDrawArrays(GL_TRIANGLES, range.first, range.count);
    }
}

int main(int argc, char** argv)
{
    const bool smokeTest = std::any_of(argv + 1, argv + argc, [](const char* arg) {
        return std::string(arg) == "--smoke-test";
    });

    try {
        if (!glfwInit()) {
            throw std::runtime_error("GLFW initialization failed");
        }

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_VISIBLE, smokeTest ? GLFW_FALSE : GLFW_TRUE);

        GLFWwindow* window = glfwCreateWindow(960, 540, "Projet OpenGL - etape 6", nullptr, nullptr);
        if (!window) {
            glfwTerminate();
            throw std::runtime_error("Window creation failed");
        }

        AppState state{};
        glfwSetWindowUserPointer(window, &state);
        glfwSetMouseButtonCallback(window, mouseButtonCallback);
        glfwSetCursorPosCallback(window, cursorPositionCallback);
        glfwSetScrollCallback(window, scrollCallback);
        glfwSetKeyCallback(window, keyCallback);

        glfwMakeContextCurrent(window);
        glfwSwapInterval(smokeTest ? 0 : 1);

        glewExperimental = GL_TRUE;
        const GLenum glewStatus = glewInit();
        glGetError();
        if (glewStatus != GLEW_OK) {
            throw std::runtime_error(reinterpret_cast<const char*>(glewGetErrorString(glewStatus)));
        }

        glEnable(GL_DEPTH_TEST);

        const GLuint program = createProgram(
            findResource("shaders/phong.vert"),
            findResource("shaders/phong.frag"));
        bindCameraBlock(program, 0);
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program, "uDiffuseTexture"), 0);
        GLuint cameraUbo = createCameraUbo(0);

        const GLuint screenProgram = createProgram(
            findResource("shaders/screen.vert"),
            findResource("shaders/screen.frag"));
        glUseProgram(screenProgram);
        glUniform1i(glGetUniformLocation(screenProgram, "uSceneTexture"), 0);

        Mesh cube = createCubeMesh();
        Mesh crystal = loadObjModel(findResource("assets/models/crystal.obj"));
        ScreenQuad screenQuad = createScreenQuad();
        Framebuffer sceneFramebuffer = createFramebuffer(960, 540);

        const Vec3 lightPosition{0.2f, 2.25f, -2.15f};
        const std::array<Object, 4> cubeObjects = {
            Object{{-2.75f, -0.35f, -0.15f}, {0.0f, 0.08f, 0.0f}, {0.55f, 1.45f, 0.55f}, {0.82f, 0.45f, 0.32f}},
            Object{{2.65f, -0.35f, -0.85f}, {0.18f, 0.55f, -0.14f}, {0.70f, 0.70f, 0.70f}, {0.28f, 0.48f, 0.68f}},
            Object{{0.0f, -1.55f, -0.10f}, {0.0f, 0.0f, 0.0f}, {6.25f, 0.08f, 4.35f}, {0.34f, 0.36f, 0.34f}},
            Object{lightPosition, {0.0f, 0.0f, 0.0f}, {0.25f, 0.25f, 0.25f}, {1.0f, 0.92f, 0.55f}},
        };

        std::cout << "Projet OpenGL - etape 6: UBO camera + ambiante hemispherique\n";
        std::cout << "Controls: left mouse = orbit, wheel = zoom, P = post-process, R = reset, Esc = quit\n";

        do {
            int width = 0;
            int height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            height = std::max(height, 1);
            width = std::max(width, 1);

            if (sceneFramebuffer.width != width || sceneFramebuffer.height != height) {
                destroyFramebuffer(sceneFramebuffer);
                sceneFramebuffer = createFramebuffer(width, height);
            }

            const float aspect = static_cast<float>(width) / static_cast<float>(height);
            const Vec3 eye = cameraPosition(state);
            const Mat4 view = lookAt(eye, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
            const Mat4 projection = perspective(60.0f * kPi / 180.0f, aspect, 0.1f, 100.0f);
            updateCameraUbo(cameraUbo, view, projection);

            const float time = static_cast<float>(glfwGetTime());

            glBindFramebuffer(GL_FRAMEBUFFER, sceneFramebuffer.fbo);
            glViewport(0, 0, sceneFramebuffer.width, sceneFramebuffer.height);
            glEnable(GL_DEPTH_TEST);
            glClearColor(0.025f, 0.032f, 0.045f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            glUseProgram(program);
            setVec3(program, "uLightPosition", lightPosition);
            setVec3(program, "uLightColor", {1.0f, 0.94f, 0.82f});
            setVec3(program, "uCameraPosition", eye);
            setVec3(program, "uSkyColor", {0.38f, 0.48f, 0.68f});
            setVec3(program, "uGroundColor", {0.16f, 0.14f, 0.12f});

            for (std::size_t i = 0; i < cubeObjects.size(); ++i) {
                Object object = cubeObjects[i];
                if (i < 2) {
                    object.rotation.y += time * (0.35f + static_cast<float>(i) * 0.20f);
                }
                drawMesh(program, cube, object);
            }

            const Object crystalObject{
                {0.0f, 0.0f, 0.05f},
                {0.10f, time * 0.32f, 0.0f},
                {1.25f, 1.25f, 1.25f},
                {1.0f, 1.0f, 1.0f},
            };
            drawMesh(program, crystal, crystalObject);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, width, height);
            glDisable(GL_DEPTH_TEST);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);

            glUseProgram(screenProgram);
            glUniform1i(glGetUniformLocation(screenProgram, "uPostMode"), state.postMode);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, sceneFramebuffer.colorTexture);
            glBindVertexArray(screenQuad.vao);
            glDrawArrays(GL_TRIANGLES, 0, 6);

            glfwSwapBuffers(window);
            glfwPollEvents();

            if (smokeTest) {
                break;
            }
        } while (!glfwWindowShouldClose(window));

        destroyFramebuffer(sceneFramebuffer);
        destroyScreenQuad(screenQuad);
        destroyMesh(crystal);
        destroyMesh(cube);
        glDeleteBuffers(1, &cameraUbo);
        glDeleteProgram(screenProgram);
        glDeleteProgram(program);
        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "Error: " << exception.what() << '\n';
        glfwTerminate();
        return 1;
    }
}
