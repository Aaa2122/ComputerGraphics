#pragma once

#include <GL/glew.h>

class GLShader
{
public:
    GLShader();
    ~GLShader();

    bool LoadVertexShader(const char* filename);
    bool LoadFragmentShader(const char* filename);
    bool Create();
    void Destroy();

    GLuint GetProgram() const { return m_Program; }

private:
    static GLuint LoadShaderFromFile(GLenum type, const char* filename);

    GLuint m_VertexShader = 0;
    GLuint m_FragmentShader = 0;
    GLuint m_Program = 0;
};
