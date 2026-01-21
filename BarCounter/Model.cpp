#include "Model.h"
#include "func.h"
#include "globals.h"

void Model::renderDepth(GLuint depthProgram, const glm::mat4& modelMatrix,
    const glm::mat4& lightSpace, GLuint mode)
{
    glUseProgram(depthProgram);

    GLint loc = glGetUniformLocation(depthProgram, "M");
    if (loc >= 0) glUniformMatrix4fv(loc, 1, GL_FALSE, &modelMatrix[0][0]);

    loc = glGetUniformLocation(depthProgram, "lightSpace");
    if (loc >= 0) glUniformMatrix4fv(loc, 1, GL_FALSE, &lightSpace[0][0]);

    glBindVertexArray(vao);
    if (indices_count > 0)
        glDrawElements(mode, (GLsizei)indices_count, GL_UNSIGNED_INT, 0);
    else
        glDrawArrays(mode, 0, (GLsizei)vertices_count);
}

void Model::render(GLuint mode)
{
    glUseProgram(shader_programme);

    // texture (если есть)
    if (texture_id != 0)
    {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture_id);
        GLuint loc = glGetUniformLocation(shader_programme, "diffuseTex");
        if (loc != static_cast<GLuint>(-1)) glUniform1i(loc, 0);
        GLuint useTex = glGetUniformLocation(shader_programme, "useTexture");
        if (useTex != static_cast<GLuint>(-1)) glUniform1i(useTex, 1);
    }
    else
    {
        GLuint useTex = glGetUniformLocation(shader_programme, "useTexture");
        if (useTex != static_cast<GLuint>(-1)) glUniform1i(useTex, 0);
    }

    glBindVertexArray(vao);
    if (indices_count > 0)
        glDrawElements(mode, static_cast<GLsizei>(indices_count), GL_UNSIGNED_INT, 0);
    else
        glDrawArrays(mode, 0, static_cast<GLsizei>(vertices_count));
}

void Model::render(glm::mat4 MVPMatrix, GLuint mode)
{
    glUseProgram(shader_programme);

    GLuint MVP = glGetUniformLocation(shader_programme, "MVP");
    glUniformMatrix4fv(MVP, 1, GL_FALSE, &MVPMatrix[0][0]);

    glBindVertexArray(vao);
    if (indices_count > 0)
        glDrawElements(mode, static_cast<GLsizei>(indices_count), GL_UNSIGNED_INT, 0);
    else
        glDrawArrays(mode, 0, static_cast<GLsizei>(vertices_count));
}

void Model::render(glm::mat4 modelMatrix, glm::mat4 viewMatrix, glm::mat4 projMatrix, GLuint mode)
{
    glUseProgram(shader_programme);

    GLuint Matrix = glGetUniformLocation(shader_programme, "M");
    glUniformMatrix4fv(Matrix, 1, GL_FALSE, &modelMatrix[0][0]);
    Matrix = glGetUniformLocation(shader_programme, "V");
    glUniformMatrix4fv(Matrix, 1, GL_FALSE, &viewMatrix[0][0]);
    Matrix = glGetUniformLocation(shader_programme, "P");
    glUniformMatrix4fv(Matrix, 1, GL_FALSE, &projMatrix[0][0]);

    // texture (если есть)
    if (texture_id != 0)
    {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture_id);
        GLuint loc = glGetUniformLocation(shader_programme, "diffuseTex");
        if (loc != static_cast<GLuint>(-1)) glUniform1i(loc, 0);
        GLuint useTex = glGetUniformLocation(shader_programme, "useTexture");
        if (useTex != static_cast<GLuint>(-1)) glUniform1i(useTex, 1);
    }
    else
    {
        GLuint useTex = glGetUniformLocation(shader_programme, "useTexture");
        if (useTex != static_cast<GLuint>(-1)) glUniform1i(useTex, 0);
    }

    glBindVertexArray(vao);
    if (indices_count > 0)
        glDrawElements(mode, static_cast<GLsizei>(indices_count), GL_UNSIGNED_INT, 0);
    else
        glDrawArrays(mode, 0, static_cast<GLsizei>(vertices_count));
}

void Model::load_coords(glm::vec3* vertices, size_t count)
{
    vertices_count = count;

    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, count * sizeof(glm::vec3), vertices, GL_STATIC_DRAW);

    glBindVertexArray(vao);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glEnableVertexAttribArray(0);
}

void Model::load_colors(glm::vec3* colors, size_t count)
{
    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, count * sizeof(glm::vec3), colors, GL_STATIC_DRAW);

    glBindVertexArray(vao);

    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glEnableVertexAttribArray(1);
}

void Model::load_normals(glm::vec3* normals, size_t count)
{
    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, count * sizeof(glm::vec3), normals, GL_STATIC_DRAW);

    glBindVertexArray(vao);

    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glEnableVertexAttribArray(2);
}

void Model::load_texcoords(glm::vec2* texcoords, size_t count)
{
    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, count * sizeof(glm::vec2), texcoords, GL_STATIC_DRAW);

    glBindVertexArray(vao);

    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, 0, NULL);
    glEnableVertexAttribArray(3);
}

void Model::load_indices(GLuint* indices, size_t count)
{
    indices_count = count;

    glBindVertexArray(vao);

    GLuint elementbuffer = 0;
    glGenBuffers(1, &elementbuffer);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, elementbuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, count * sizeof(GLuint), indices, GL_STATIC_DRAW);
}

void Model::load_shaders(const char* vert, const char* frag)
{
    GLint result = GL_FALSE;
    int infoLogLength = 0;

    shader_programme = glCreateProgram();

    string vstext = LoadShader(vert);
    const char* vertex_shader = vstext.c_str();
    string fstext = LoadShader(frag);
    const char* fragment_shader = fstext.c_str();

    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertex_shader, NULL);
    glCompileShader(vs);

    glGetShaderiv(vs, GL_COMPILE_STATUS, &result);
    glGetShaderiv(vs, GL_INFO_LOG_LENGTH, &infoLogLength);
    if (infoLogLength > 0)
    {
        char* errorMessage = new char[infoLogLength + 1];
        glGetShaderInfoLog(vs, infoLogLength, NULL, errorMessage);
        std::cout << errorMessage;
        delete[] errorMessage;
    }

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragment_shader, NULL);
    glCompileShader(fs);

    glGetShaderiv(fs, GL_COMPILE_STATUS, &result);
    glGetShaderiv(fs, GL_INFO_LOG_LENGTH, &infoLogLength);
    if (infoLogLength > 0)
    {
        char* errorMessage = new char[infoLogLength + 1];
        glGetShaderInfoLog(fs, infoLogLength, NULL, errorMessage);
        std::cout << errorMessage;
        delete[] errorMessage;
    }

    glAttachShader(shader_programme, vs);
    glAttachShader(shader_programme, fs);

    // Привязка атрибутов (должна совпадать с layout/именами в шейдере)
    glBindAttribLocation(shader_programme, 0, "vertex_position");
    glBindAttribLocation(shader_programme, 1, "vertex_color");
    glBindAttribLocation(shader_programme, 2, "vertex_normal");
    glBindAttribLocation(shader_programme, 3, "vertex_uv");

    glLinkProgram(shader_programme);

    glDeleteShader(vs);
    glDeleteShader(fs);
}
