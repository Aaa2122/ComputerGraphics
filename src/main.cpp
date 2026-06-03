#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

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

GLuint createTriangleVao()
{
    const std::array<float, 18> vertices = {
        // position       // color
        -0.6f, -0.5f,     1.0f, 0.25f, 0.20f, 1.0f,
         0.6f, -0.5f,     0.20f, 0.75f, 1.0f, 1.0f,
         0.0f,  0.6f,     1.0f, 0.85f, 0.25f, 1.0f,
    };

    GLuint vao = 0;
    GLuint vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), vertices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

    glBindVertexArray(0);
    return vao;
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

        GLFWwindow* window = glfwCreateWindow(960, 540, "Projet OpenGL - etape 1", nullptr, nullptr);
        if (!window) {
            glfwTerminate();
            throw std::runtime_error("Window creation failed");
        }

        glfwMakeContextCurrent(window);
        glfwSwapInterval(smokeTest ? 0 : 1);

        glewExperimental = GL_TRUE;
        const GLenum glewStatus = glewInit();
        glGetError();
        if (glewStatus != GLEW_OK) {
            throw std::runtime_error(reinterpret_cast<const char*>(glewGetErrorString(glewStatus)));
        }

        const GLuint program = createProgram(
            findResource("shaders/basic.vert"),
            findResource("shaders/basic.frag"));
        const GLuint vao = createTriangleVao();

        std::cout << "Projet OpenGL - etape 1: fenetre + triangle\n";
        std::cout << "OpenGL: " << glGetString(GL_VERSION) << "\n";

        do {
            int width = 0;
            int height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            glViewport(0, 0, width, height);

            glClearColor(0.05f, 0.055f, 0.065f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);

            glUseProgram(program);
            glBindVertexArray(vao);
            glDrawArrays(GL_TRIANGLES, 0, 3);

            glfwSwapBuffers(window);
            glfwPollEvents();

            if (smokeTest) {
                break;
            }
        } while (!glfwWindowShouldClose(window));

        glDeleteVertexArrays(1, &vao);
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
