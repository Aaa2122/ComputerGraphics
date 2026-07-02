#include "GLShader.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

GLShader::GLShader() {}
GLShader::~GLShader() {}

GLuint GLShader::LoadShaderFromFile(GLenum type, const char* filename)
{
    std::ifstream file(filename);
    if (!file.is_open()) {
        fprintf(stderr, "Erreur: impossible d'ouvrir le shader '%s'\n", filename);
        return 0;
    }

    std::stringstream ss;
    ss << file.rdbuf();
    std::string source = ss.str();
    const char* src = source.c_str();

    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char log[512];
        glGetShaderInfoLog(shader, 512, nullptr, log);
        fprintf(stderr, "Erreur de compilation shader '%s':\n%s\n", filename, log);
        glDeleteShader(shader);
        return 0;
    }

    printf("Shader '%s' compile avec succes.\n", filename);
    return shader;
}

bool GLShader::LoadVertexShader(const char* filename)
{
    m_VertexShader = LoadShaderFromFile(GL_VERTEX_SHADER, filename);
    return m_VertexShader != 0;
}

bool GLShader::LoadFragmentShader(const char* filename)
{
    m_FragmentShader = LoadShaderFromFile(GL_FRAGMENT_SHADER, filename);
    return m_FragmentShader != 0;
}

bool GLShader::Create()
{
    m_Program = glCreateProgram();

    if (m_VertexShader)
        glAttachShader(m_Program, m_VertexShader);
    if (m_FragmentShader)
        glAttachShader(m_Program, m_FragmentShader);

    glLinkProgram(m_Program);

    GLint success;
    glGetProgramiv(m_Program, GL_LINK_STATUS, &success);
    if (!success) {
        char log[512];
        glGetProgramInfoLog(m_Program, 512, nullptr, log);
        fprintf(stderr, "Erreur de linkage du shader program:\n%s\n", log);
        return false;
    }

    // Detacher et supprimer les shaders apres le linkage
    if (m_VertexShader) {
        glDetachShader(m_Program, m_VertexShader);
        glDeleteShader(m_VertexShader);
        m_VertexShader = 0;
    }
    if (m_FragmentShader) {
        glDetachShader(m_Program, m_FragmentShader);
        glDeleteShader(m_FragmentShader);
        m_FragmentShader = 0;
    }

    printf("Shader program linke avec succes (id=%u).\n", m_Program);
    return true;
}

void GLShader::Destroy()
{
    if (m_Program) {
        glDeleteProgram(m_Program);
        m_Program = 0;
    }
}
