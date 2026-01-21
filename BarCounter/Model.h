#pragma once

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <iostream>
#include <string>
#include <fstream>
#include <sstream>
#include <vector>

using namespace std;

// Простая модель: VAO + VBO атрибуты + шейдерная программа.
// Для курсовой расширено: нормали + UV + 1 текстура.
class Model
{
public:
    // Конструктор: создаёт VAO и запоминает окно.
    explicit Model(GLFWwindow* w)
    {
        glGenVertexArrays(1, &vao);
        window = w;
    }

    ~Model() = default;

    // Рендеры
    void render(GLuint mode = GL_TRIANGLES);
    void render(glm::mat4 MVPMatrix, GLuint mode);
    void render(glm::mat4 modelMatrix, glm::mat4 viewMatrix, glm::mat4 projMatrix, GLuint mode);

    // Загрузка атрибутов
    void load_coords(glm::vec3* vertices, size_t count);
    void load_colors(glm::vec3* colors, size_t count);
    void load_normals(glm::vec3* normals, size_t count);
    void load_texcoords(glm::vec2* texcoords, size_t count);
    void load_indices(GLuint* indices, size_t count);

    // Шейдеры
    void load_shaders(const char* vert, const char* frag);
    void renderDepth(GLuint depthProgram, const glm::mat4& modelMatrix,
        const glm::mat4& lightSpace, GLuint mode);


    // Текстура
    void set_texture(GLuint tex_id) { texture_id = tex_id; }
    // Доступ к шейдерной программе (чтобы выставлять uniform-переменные).
    GLuint program() const { return shader_programme; }


private:
    GLuint vao = static_cast<GLuint>(-1);

    size_t vertices_count = 0;
    size_t indices_count = 0;

    GLuint shader_programme = static_cast<GLuint>(-1);

    GLuint texture_id = 0; // 0 = без текстуры

    GLFWwindow* window = nullptr;
};
