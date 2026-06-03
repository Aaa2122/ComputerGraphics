#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

constexpr float kPi = 3.14159265358979323846f;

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
        return {0.0f, 0.0f, 0.0f};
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

struct Mesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLsizei vertexCount = 0;
};

Mesh createCubeMesh()
{
    const std::array<float, 216> vertices = {
        // position           // color
        -1.0f, -1.0f,  1.0f,  0.95f, 0.35f, 0.25f,
         1.0f, -1.0f,  1.0f,  0.95f, 0.35f, 0.25f,
         1.0f,  1.0f,  1.0f,  0.95f, 0.35f, 0.25f,
         1.0f,  1.0f,  1.0f,  0.95f, 0.35f, 0.25f,
        -1.0f,  1.0f,  1.0f,  0.95f, 0.35f, 0.25f,
        -1.0f, -1.0f,  1.0f,  0.95f, 0.35f, 0.25f,

        -1.0f, -1.0f, -1.0f,  0.25f, 0.55f, 0.95f,
        -1.0f,  1.0f, -1.0f,  0.25f, 0.55f, 0.95f,
         1.0f,  1.0f, -1.0f,  0.25f, 0.55f, 0.95f,
         1.0f,  1.0f, -1.0f,  0.25f, 0.55f, 0.95f,
         1.0f, -1.0f, -1.0f,  0.25f, 0.55f, 0.95f,
        -1.0f, -1.0f, -1.0f,  0.25f, 0.55f, 0.95f,

        -1.0f,  1.0f,  1.0f,  0.35f, 0.85f, 0.45f,
         1.0f,  1.0f,  1.0f,  0.35f, 0.85f, 0.45f,
         1.0f,  1.0f, -1.0f,  0.35f, 0.85f, 0.45f,
         1.0f,  1.0f, -1.0f,  0.35f, 0.85f, 0.45f,
        -1.0f,  1.0f, -1.0f,  0.35f, 0.85f, 0.45f,
        -1.0f,  1.0f,  1.0f,  0.35f, 0.85f, 0.45f,

        -1.0f, -1.0f,  1.0f,  0.92f, 0.80f, 0.25f,
        -1.0f, -1.0f, -1.0f,  0.92f, 0.80f, 0.25f,
         1.0f, -1.0f, -1.0f,  0.92f, 0.80f, 0.25f,
         1.0f, -1.0f, -1.0f,  0.92f, 0.80f, 0.25f,
         1.0f, -1.0f,  1.0f,  0.92f, 0.80f, 0.25f,
        -1.0f, -1.0f,  1.0f,  0.92f, 0.80f, 0.25f,

         1.0f, -1.0f,  1.0f,  0.80f, 0.40f, 0.90f,
         1.0f, -1.0f, -1.0f,  0.80f, 0.40f, 0.90f,
         1.0f,  1.0f, -1.0f,  0.80f, 0.40f, 0.90f,
         1.0f,  1.0f, -1.0f,  0.80f, 0.40f, 0.90f,
         1.0f,  1.0f,  1.0f,  0.80f, 0.40f, 0.90f,
         1.0f, -1.0f,  1.0f,  0.80f, 0.40f, 0.90f,

        -1.0f, -1.0f,  1.0f,  0.20f, 0.80f, 0.85f,
        -1.0f,  1.0f,  1.0f,  0.20f, 0.80f, 0.85f,
        -1.0f,  1.0f, -1.0f,  0.20f, 0.80f, 0.85f,
        -1.0f,  1.0f, -1.0f,  0.20f, 0.80f, 0.85f,
        -1.0f, -1.0f, -1.0f,  0.20f, 0.80f, 0.85f,
        -1.0f, -1.0f,  1.0f,  0.20f, 0.80f, 0.85f,
    };

    Mesh mesh{};
    mesh.vertexCount = static_cast<GLsizei>(vertices.size() / 6);

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);

    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), vertices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));

    glBindVertexArray(0);
    return mesh;
}

struct Object {
    Vec3 position;
    Vec3 rotation;
    Vec3 scale;
};

struct AppState {
    float yaw = 0.7f;
    float pitch = 0.35f;
    float radius = 9.0f;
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
    }
}

void drawObject(GLuint program, const Mesh& mesh, const Mat4& viewProjection, const Object& object)
{
    const Mat4 world = buildWorld(object.position, object.rotation, object.scale);
    const Mat4 mvp = viewProjection * world;

    setMat4(program, "uMvp", mvp);

    glBindVertexArray(mesh.vao);
    glDrawArrays(GL_TRIANGLES, 0, mesh.vertexCount);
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

        GLFWwindow* window = glfwCreateWindow(960, 540, "Projet OpenGL - etape 2", nullptr, nullptr);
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
            findResource("shaders/basic.vert"),
            findResource("shaders/basic.frag"));
        const Mesh cube = createCubeMesh();

        const std::array<Object, 4> objects = {
            Object{{-3.0f, 0.0f, 0.0f}, {0.0f, 0.4f, 0.0f}, {0.9f, 1.4f, 0.9f}},
            Object{{0.0f, 0.0f, 0.0f}, {0.2f, 0.0f, 0.0f}, {1.3f, 0.6f, 1.1f}},
            Object{{2.8f, 0.0f, -1.2f}, {0.0f, 0.6f, 0.3f}, {0.8f, 0.8f, 1.6f}},
            Object{{0.0f, -1.5f, 0.0f}, {0.0f, 0.0f, 0.0f}, {5.5f, 0.12f, 4.0f}},
        };

        std::cout << "Projet OpenGL - etape 2: scene 3D + camera orbitale\n";
        std::cout << "Controls: left mouse = orbit, wheel = zoom, R = reset, Esc = quit\n";

        do {
            int width = 0;
            int height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            height = std::max(height, 1);
            glViewport(0, 0, width, height);

            const float aspect = static_cast<float>(std::max(width, 1)) / static_cast<float>(height);
            const Vec3 eye = cameraPosition(state);
            const Mat4 view = lookAt(eye, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
            const Mat4 projection = perspective(60.0f * kPi / 180.0f, aspect, 0.1f, 100.0f);
            const Mat4 viewProjection = projection * view;

            const float time = static_cast<float>(glfwGetTime());

            glClearColor(0.05f, 0.055f, 0.065f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            glUseProgram(program);
            for (std::size_t i = 0; i < objects.size(); ++i) {
                Object object = objects[i];
                if (i < 3) {
                    object.rotation.y += time * (0.35f + static_cast<float>(i) * 0.15f);
                }
                drawObject(program, cube, viewProjection, object);
            }

            glfwSwapBuffers(window);
            glfwPollEvents();

            if (smokeTest) {
                break;
            }
        } while (!glfwWindowShouldClose(window));

        glDeleteVertexArrays(1, &cube.vao);
        glDeleteBuffers(1, &cube.vbo);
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
