#include "func.h"
#include "globals.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <unordered_map>

bool loadOBJ_ByMtl(const char* path,
    std::unordered_map<std::string, MeshData>& outParts)
{
    using std::string;
    using std::vector;

    // временные массивы "как в файле"
    vector<glm::vec3> temp_vertices;
    vector<glm::vec2> temp_textures;
    vector<glm::vec3> temp_normals;

    std::ifstream file(path, std::ios::in);
    if (!file.is_open())
        return false;

    outParts.clear();

    string currentMtl = "DEFAULT";
    string line;

    while (std::getline(file, line))
    {
        if (line.empty()) continue;

        std::stringstream ls(line);
        string prefix;
        ls >> prefix;

        if (prefix == "v")
        {
            glm::vec3 v;
            ls >> v.x >> v.y >> v.z;
            temp_vertices.push_back(v);
        }
        else if (prefix == "vt")
        {
            glm::vec2 vt;
            ls >> vt.x >> vt.y;
            temp_textures.push_back(vt);
        }
        else if (prefix == "vn")
        {
            glm::vec3 vn;
            ls >> vn.x >> vn.y >> vn.z;
            temp_normals.push_back(vn);
        }
        else if (prefix == "usemtl")
        {
            ls >> currentMtl;
            if (currentMtl.empty()) currentMtl = "DEFAULT";
            // создадим запись заранее
            (void)outParts[currentMtl];
        }
        else if (prefix == "f")
        {
            // соберем вершины грани в векторы
            vector<unsigned int> vIdx, vtIdx, nIdx;
            string vertToken;

            while (ls >> vertToken)
            {
                unsigned int v = 0, vt = 0, vn = 0;

                size_t p1 = vertToken.find('/');
                if (p1 == string::npos)
                {
                    v = (unsigned)std::stoi(vertToken);
                }
                else
                {
                    string sV = vertToken.substr(0, p1);
                    string sVT, sVN;

                    size_t p2 = vertToken.find('/', p1 + 1);
                    if (p2 == string::npos)
                    {
                        sVT = vertToken.substr(p1 + 1);
                    }
                    else
                    {
                        if (p2 > p1 + 1)
                            sVT = vertToken.substr(p1 + 1, p2 - p1 - 1);
                        sVN = vertToken.substr(p2 + 1);
                    }

                    if (!sV.empty())  v = (unsigned)std::stoi(sV);
                    if (!sVT.empty()) vt = (unsigned)std::stoi(sVT);
                    if (!sVN.empty()) vn = (unsigned)std::stoi(sVN);
                }

                vIdx.push_back(v);
                vtIdx.push_back(vt);
                nIdx.push_back(vn);
            }

            if (vIdx.size() < 3) continue;

            MeshData& md = outParts[currentMtl];

            // триангуляция веером: (0, i, i+1)
            for (size_t i = 1; i + 1 < vIdx.size(); ++i)
            {
                unsigned int idsV[3] = { vIdx[0],  vIdx[i],  vIdx[i + 1] };
                unsigned int idsVT[3] = { vtIdx[0], vtIdx[i], vtIdx[i + 1] };
                unsigned int idsN[3] = { nIdx[0],  nIdx[i],  nIdx[i + 1] };

                for (int k = 0; k < 3; ++k)
                {
                    unsigned int vIndex = idsV[k];
                    unsigned int vtIndex = idsVT[k];
                    unsigned int nIndex = idsN[k];

                    if (vIndex == 0 || vIndex > temp_vertices.size())
                        continue;

                    md.v.push_back(temp_vertices[vIndex - 1]);

                    if (vtIndex > 0 && vtIndex <= temp_textures.size())
                        md.uv.push_back(temp_textures[vtIndex - 1]);
                    else
                        md.uv.push_back(glm::vec2(0.0f, 0.0f));

                    if (nIndex > 0 && nIndex <= temp_normals.size())
                        md.n.push_back(temp_normals[nIndex - 1]);
                    else
                        md.n.push_back(glm::vec3(0.0f, 1.0f, 0.0f));
                }
            }
        }
        else
        {
            // остальное игнорируем
            continue;
        }
    }

    file.close();

    // Удалим пустые части (на всякий)
    for (auto it = outParts.begin(); it != outParts.end(); )
    {
        if (it->second.v.empty()) it = outParts.erase(it);
        else ++it;
    }

    return !outParts.empty();
}


GLuint LoadTexture(const char* path)
{
    GLuint textureID;
    glGenTextures(1, &textureID);

    int width, height, channels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(path, &width, &height, &channels, 0);

    if (data)
    {
        GLenum format = GL_RGB;
        if (channels == 1) format = GL_RED;
        else if (channels == 3) format = GL_RGB;
        else if (channels == 4) format = GL_RGBA;

        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(
            GL_TEXTURE_2D, 0, format,
            width, height, 0,
            format, GL_UNSIGNED_BYTE, data
        );
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(data);
    }
    else
    {
        std::cout << "Failed to load texture: " << path << std::endl;
        stbi_image_free(data);
    }

    return textureID;
}

string LoadShader(const char* filename)
{
    string res;
    ifstream file(filename, ios::in);
    if (file.is_open()) {
        std::stringstream sstr; // Буфер для чтения
        sstr << file.rdbuf(); // Считываем файл
        res = sstr.str();   //Получаем строку из буфера
        file.close();       //Закрываем файл
    }
    return res;
}
bool RotationMode = true;
float CamSpeed = 0.02f;

GLFWwindow* InitAll(int w, int h, bool Fullscreen)
{
    //В глобальные переменные сохраняем размеры окна
    WinWidth = w;
    WinHeight = h;

    //Создаём переменную для хранения ID окна
    GLFWwindow* window = nullptr;

    //Подключение GLFW
    if (!glfwInit()) {
        cerr << "ERROR: could not start GLFW3\n";
        exit(-1);
    }

    // Это для MacOS
    /*glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);*/


    //В зависимости от режима экрана создаётся окно с заголовком Capybara OpenGL
    if (Fullscreen)
    {

        GLFWmonitor* mon = glfwGetPrimaryMonitor();
        const GLFWvidmode* vmode = glfwGetVideoMode(mon);
        WinWidth = vmode->width;
        WinHeight = vmode->height;
        window = glfwCreateWindow(WinWidth, WinHeight, "Bar Counter", mon, NULL);

    }
    else
        window = glfwCreateWindow(WinWidth, WinHeight, "Bar Counter", NULL, NULL);

    //Привязываются функции для обработки событий
    glfwSetWindowSizeCallback(window, window_size_callback);
    glfwSetKeyCallback(window, key_callback);

    //Активируется контекст окна
    glfwMakeContextCurrent(window);

    //Подключение новейшей из доступных версий OpenGL
    glewExperimental = GL_TRUE;

    //Подключение функций OpenGL
    if (glewInit() != GLEW_OK) {
        cerr << "ERROR: could not start GLEW\n";
        return nullptr;
    }

    //Если дошли до сюда - возвращаем окно
    return window;
}

void EndAll()
{
    //Просто выключение GLFW
    //Сюда же можно добавить очистку памяти если будет нужно
    glfwTerminate();
}

void window_size_callback(GLFWwindow* window, int width, int height)
{
    //Просто меняем глобальные переменные
    WinWidth = width;
    WinHeight = height;
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    //Смена направления вращения модели.
    if (key == GLFW_KEY_1 && action == GLFW_PRESS)
    {
        RotationMode = !RotationMode;
    }
    //Управление камерой - WASD перемещение, - и = удаление и приближение
    if (key == GLFW_KEY_W && (action == GLFW_REPEAT || action == GLFW_PRESS))
    {
        CamTarget.y += CamSpeed;
        CamMoved = true;
    }
    if (key == GLFW_KEY_S && (action == GLFW_REPEAT || action == GLFW_PRESS))
    {
        CamTarget.y -= CamSpeed;
        CamMoved = true;
    }
    if (key == GLFW_KEY_D && (action == GLFW_REPEAT || action == GLFW_PRESS))
    {
        CamTarget.x -= CamSpeed;
        CamMoved = true;
    }
    if (key == GLFW_KEY_A && (action == GLFW_REPEAT || action == GLFW_PRESS))
    {
        CamTarget.x += CamSpeed;
        CamMoved = true;
    }
    if (key == GLFW_KEY_EQUAL && (action == GLFW_REPEAT || action == GLFW_PRESS))
    {
        CamPosition.z += CamSpeed;
        CamMoved = true;
    }
    if (key == GLFW_KEY_MINUS && (action == GLFW_REPEAT || action == GLFW_PRESS))
    {
        CamPosition.z -= CamSpeed;
        CamMoved = true;
    }
    
}

bool loadOBJ(const char* path,
    std::vector<glm::vec3>& outVertices,
    std::vector<glm::vec2>& outTextures,
    std::vector<glm::vec3>& outNormals)
{
    using std::string;
    using std::vector;

    // Временные массивы "как в файле"
    vector<glm::vec3> temp_vertices;
    vector<glm::vec2> temp_textures;
    vector<glm::vec3> temp_normals;

    // Индексы для треугольников (уже после триангуляции)
    vector<unsigned int> vertexIndices;
    vector<unsigned int> vtIndices;
    vector<unsigned int> normalIndices;

    std::ifstream file(path, std::ios::in);
    if (!file.is_open())
        return false;

    outVertices.clear();
    outTextures.clear();
    outNormals.clear();

    string line;
    while (std::getline(file, line))
    {
        if (line.empty())
            continue;

        std::stringstream ls(line);
        string prefix;
        ls >> prefix;

        if (prefix == "v")
        {
            glm::vec3 v;
            ls >> v.x >> v.y >> v.z;
            temp_vertices.push_back(v);
        }
        else if (prefix == "vt")
        {
            glm::vec2 vt;
            ls >> vt.x >> vt.y;
            temp_textures.push_back(vt);
        }
        else if (prefix == "vn")
        {
            glm::vec3 vn;
            ls >> vn.x >> vn.y >> vn.z;
            temp_normals.push_back(vn);
        }
        else if (prefix == "f")
        {
            // Собираем вершины грани в векторы
            vector<unsigned int> vIdx, vtIdx, nIdx;
            string vertToken;

            while (ls >> vertToken)
            {
                // Ожидаемые форматы:
                // v, v/vt, v//vn, v/vt/vn
                unsigned int v = 0, vt = 0, vn = 0;

                size_t p1 = vertToken.find('/');
                if (p1 == string::npos)
                {
                    // только v
                    v = static_cast<unsigned int>(std::stoi(vertToken));
                }
                else
                {
                    string sV = vertToken.substr(0, p1);
                    string sVT, sVN;

                    size_t p2 = vertToken.find('/', p1 + 1);
                    if (p2 == string::npos)
                    {
                        // v/vt
                        sVT = vertToken.substr(p1 + 1);
                    }
                    else
                    {
                        // либо v//vn, либо v/vt/vn
                        if (p2 > p1 + 1)
                            sVT = vertToken.substr(p1 + 1, p2 - p1 - 1);
                        // если p2 == p1+1 ? v//vn, vt отсутствует

                        sVN = vertToken.substr(p2 + 1);
                    }

                    if (!sV.empty())
                        v = static_cast<unsigned int>(std::stoi(sV));
                    if (!sVT.empty())
                        vt = static_cast<unsigned int>(std::stoi(sVT));
                    if (!sVN.empty())
                        vn = static_cast<unsigned int>(std::stoi(sVN));
                }

                vIdx.push_back(v);
                vtIdx.push_back(vt);
                nIdx.push_back(vn);
            }

            // Триангуляция полигона (веер: 0, i, i+1)
            if (vIdx.size() < 3)
                continue;

            for (size_t i = 1; i + 1 < vIdx.size(); ++i)
            {
                // v
                vertexIndices.push_back(vIdx[0]);
                vertexIndices.push_back(vIdx[i]);
                vertexIndices.push_back(vIdx[i + 1]);

                // vt
                vtIndices.push_back(vtIdx[0]);
                vtIndices.push_back(vtIdx[i]);
                vtIndices.push_back(vtIdx[i + 1]);

                // vn
                normalIndices.push_back(nIdx[0]);
                normalIndices.push_back(nIdx[i]);
                normalIndices.push_back(nIdx[i + 1]);
            }
        }
        else
        {
            // Все остальные строки (mtllib, usemtl, o, g, s, # и т.п.) просто игнорируем
            continue;
        }
    }

    file.close();

    // --- Формируем выходные массивы ---
    size_t count = vertexIndices.size();

    outVertices.reserve(count);
    outTextures.reserve(count);
    outNormals.reserve(count);

    for (size_t i = 0; i < count; ++i)
    {
        unsigned int vIndex = vertexIndices[i];
        unsigned int vtIndex = (i < vtIndices.size() ? vtIndices[i] : 0u);
        unsigned int nIndex = (i < normalIndices.size() ? normalIndices[i] : 0u);

        // Вершины: должны быть всегда, иначе модель битая
        if (vIndex == 0 || vIndex > temp_vertices.size())
            continue; // перескочим проблемную вершину

        glm::vec3 v = temp_vertices[vIndex - 1];
        outVertices.push_back(v);

        // Текстурные координаты (могут отсутствовать)
        if (vtIndex > 0 && vtIndex <= temp_textures.size())
        {
            glm::vec2 vt = temp_textures[vtIndex - 1];
            outTextures.push_back(vt);
        }
        else
        {
            outTextures.push_back(glm::vec2(0.0f, 0.0f));
        }

        // Нормали (могут отсутствовать)
        if (nIndex > 0 && nIndex <= temp_normals.size())
        {
            glm::vec3 vn = temp_normals[nIndex - 1];
            outNormals.push_back(vn);
        }
        else
        {
            // Если нормалей нет – подставим что-нибудь, чтобы не падать
            outNormals.push_back(glm::vec3(0.0f, 1.0f, 0.0f));
        }
    }

    return !outVertices.empty();
}


void genSphere(std::vector<GLuint>& outIndexes, std::vector<glm::vec3>& outVertices, std::vector<glm::vec2>& outTextures, std::vector<glm::vec3>& outNormals, float radius, int sectorCount, int stackCount)
{
    //Очистка выходных массивов
    outIndexes.clear();
    outNormals.clear();
    outVertices.clear();
    outTextures.clear();

    //Вспомогательные переменные для хранения промежуточных данных
    float x, y, z, xy;
    float nx, ny, nz, lengthInv = 1.0f / radius;
    float s, t;
    float sectorStep = 2.0f * PI / sectorCount;
    float stackStep = PI / stackCount;
    float sectorAngle, stackAngle;

    //Цикл по каждой параллели
    for (int i = 0; i <= stackCount; ++i)
    {
        stackAngle = PI / 2 - i * stackStep;        // начиная от PI/2 и до -PI/2
        xy = radius * cosf(stackAngle);             // r * cos(u)
        z = radius * sinf(stackAngle);              // r * sin(u)

        // На каждую параллель добавляется (sectorCount+1) вершин
        // для первой и последней совпадают позиция и нормаль, но отличаются текстурные координаты
        for (int j = 0; j <= sectorCount; ++j)
        {
            sectorAngle = j * sectorStep;           // от 0 до 2PI

            // высчитываются координаты (x, y, z)
            x = xy * cosf(sectorAngle);             // r * cos(u) * cos(v)
            y = xy * sinf(sectorAngle);             // r * cos(u) * sin(v)
            glm::vec3 vert;
            vert.x = x;
            vert.y = y;
            vert.z = z;
            outVertices.push_back(vert);

            // высчитывается вектор нормали (nx, ny, nz)
            nx = x * lengthInv;
            ny = y * lengthInv;
            nz = z * lengthInv;
            glm::vec3 norm;
            norm.x = nx;
            norm.y = ny;
            norm.z = nz;
            outNormals.push_back(norm);

            // высчитываются текстурные координаты (s, t) в диапазоне [0, 1]
            s = (float)j / sectorCount;
            t = (float)i / stackCount;
            glm::vec2 vt;
            vt.s = s;
            vt.t = t;
            outTextures.push_back(vt);
        }

        //Но координат мало - нужен порядок обхода, т.е. индексы
        int k1, k2;
        for (int i = 0; i < stackCount; ++i)
        {
            k1 = i * (sectorCount + 1);     // начало текущего меридиана
            k2 = k1 + sectorCount + 1;      // начало следующего меридиана

            for (int j = 0; j < sectorCount; ++j, ++k1, ++k2)
            {
                // Для первой и последней параллели по 1 треугольнику, для остальных - по два
                // k1 => k2 => k1+1
                if (i != 0)
                {
                    outIndexes.push_back(k1);
                    outIndexes.push_back(k2);
                    outIndexes.push_back(k1 + 1);
                }

                // k1+1 => k2 => k2+1
                if (i != (stackCount - 1))
                {
                    outIndexes.push_back(k1 + 1);
                    outIndexes.push_back(k2);
                    outIndexes.push_back(k2 + 1);
                }
            }
        }
    }
}

void genCylinder(std::vector<GLuint>& outIndexes, std::vector<glm::vec3>& outVertices, std::vector<glm::vec2>& outTextures, std::vector<glm::vec3>& outNormals, float baseRadius, float topRadius, float height, int sectorCount, int stackCount)
{
    // Очистка выходных массивов
    outIndexes.clear();
    outNormals.clear();
    outVertices.clear();
    outTextures.clear();

    float radius;

    // Вызов вспомогательной функции
    std::vector<glm::vec3> unitVertices = getUnitCircleVertices(sectorCount);

    // Генерация координат вершин боковых граней
    // Выполняется для каждой секции
    for (int i = 0; i < stackCount + 1; ++i)
    {
        //Высота и радиус текущей секции
        float h = 0 + i * (height / stackCount);
        float t = 1.0f - i / stackCount;
        radius = baseRadius + (float)i / stackCount * (topRadius - baseRadius);

        // Для каждого сектора в секции высчитываются вершины
        for (int j = 0, k = 0; j <= sectorCount; ++j, k++)
        {
            float ux = unitVertices[k].x;
            float uy = unitVertices[k].y;
            float uz = unitVertices[k].z;

            // Координаты
            glm::vec3 v;
            v.x = ux * radius;
            v.y = uy * radius;
            v.z = h;
            outVertices.push_back(v);

            // Вектор нормали
            glm::vec3 n;
            n.x = ux;
            n.y = uy;
            n.z = uz;
            outNormals.push_back(n);

            //Текстурные координаты
            glm::vec2 vt;
            vt.s = (float)j / sectorCount;
            vt.t = t;
            outTextures.push_back(vt);

        }
    }

    // Теперь надо сгенерировать вершины, описывающие основание и верхушку
    // На будущее сохраняются индексы начала и конца массива этих вершин
    int baseCenterIndex = (int)outVertices.size();
    int topCenterIndex = baseCenterIndex + sectorCount + 1;

    for (int i = 0; i < 2; ++i)
    {
        float h = 0 + i * height;
        float nz = (float)i;

        // Центральная точка
        outVertices.push_back(glm::vec3(0, 0, h));
        outNormals.push_back(glm::vec3(0, 0, nz));
        outTextures.push_back(glm::vec2(0.5, 0.5));

        radius = i ? topRadius : baseRadius;

        //Для каждой вершины в секторе высчитываются параметры
        for (int j = 0, k = 0; j < sectorCount; ++j, k++)
        {
            float ux = unitVertices[k].x;
            float uy = unitVertices[k].y;
            // координаты
            outVertices.push_back(glm::vec3(ux * radius, uy * radius, h));

            // вектор нормали
            outNormals.push_back(glm::vec3(0, 0, nz));

            // текстурные координаты
            outTextures.push_back(glm::vec2(-ux * 0.5f + 0.5f, -uy * 0.5f + 0.5f));

        }
    }

    //Теперь массив индексов

    int k1 = 0;
    int k2 = sectorCount + 1;

    // Сначала грани
    for (int i = 0; i < sectorCount * (stackCount + 2); ++i, ++k1, ++k2)
    {
        // На каждый сектор по две грани
        // k1 => k1+1 => k2
        outIndexes.push_back(k1);
        outIndexes.push_back(k1 + 1);
        outIndexes.push_back(k2);

        // k2 => k1+1 => k2+1
        outIndexes.push_back(k2);
        outIndexes.push_back(k1 + 1);
        outIndexes.push_back(k2 + 1);
    }

    // Теперь индексы основания и верхушки
    for (int i = 0, k = baseCenterIndex + 1; i < sectorCount; ++i, ++k)
    {
        if (i < sectorCount - 1)
        {
            outIndexes.push_back(baseCenterIndex);
            outIndexes.push_back(k + 1);
            outIndexes.push_back(k);
        }
        else
        {
            outIndexes.push_back(baseCenterIndex);
            outIndexes.push_back(baseCenterIndex + 1);
            outIndexes.push_back(k);
        }
    }

    for (int i = 0, k = topCenterIndex + 1; i < sectorCount; ++i, ++k)
    {
        if (i < sectorCount - 1)
        {
            outIndexes.push_back(topCenterIndex);
            outIndexes.push_back(k);
            outIndexes.push_back(k + 1);
        }
        else // Отдельно последний треугольник
        {
            outIndexes.push_back(topCenterIndex);
            outIndexes.push_back(k);
            outIndexes.push_back(topCenterIndex + 1);
        }
    }
}

std::vector<glm::vec3> getUnitCircleVertices(int sectorCount)
{
    float sectorStep = 2 * PI / sectorCount;
    float sectorAngle;

    std::vector<glm::vec3> unitCircleVertices;
    for (int i = 0; i <= sectorCount; ++i)
    {
        sectorAngle = i * sectorStep;
        glm::vec3 pos;
        pos.x = cos(sectorAngle);
        pos.y = sin(sectorAngle);
        pos.z = 0;
        unitCircleVertices.push_back(pos);
    }
    return unitCircleVertices;
}

void genTorus(std::vector<GLuint>& outIndexes, std::vector<glm::vec3>& outVertices, std::vector<glm::vec2>& outTextures, std::vector<glm::vec3>& outNormals, float outerRadius, float tubeRadius, int sectorCount, int stackCount)
{
    //Очистка выходных массивов
    outIndexes.clear();
    outNormals.clear();
    outVertices.clear();
    outTextures.clear();


    float du = 2 * PI / stackCount;
    float dv = 2 * PI / sectorCount;

    //Генерация вершин для каждой секции
    for (size_t i = 0; i < stackCount; i++) {

        float u = i * du;

        //Генерация для каждого сектора в секции
        for (size_t j = 0; j <= sectorCount; j++) {

            float v = (j % sectorCount) * dv;

            for (size_t k = 0; k < 2; k++)
            {
                float uu = u + k * du;

                // Координаты
                float x = (outerRadius + tubeRadius * cos(v)) * cos(uu);
                float y = (outerRadius + tubeRadius * cos(v)) * sin(uu);
                float z = tubeRadius * sin(v);
                outVertices.push_back(glm::vec3(x, y, z));

                // Вектор нормали
                float nx = cos(v) * cos(uu);
                float ny = cos(v) * sin(uu);
                float nz = sin(v);
                outNormals.push_back(glm::vec3(nx, ny, nz));

                // Текстурные координаты
                float tx = uu / (2 * PI);
                float ty = v / (2 * PI);
                outTextures.push_back(glm::vec2(tx, ty));

            }
            v += dv;
        }
    }

    // Массив индексов - тут есть нюанс. 
    // Координаты ранее были сформированы для ленты треугольников
    // Теперь из ленты их надо преобразовать в набор треугольников
    size_t size = outVertices.size();
    outIndexes.push_back(0);
    outIndexes.push_back(1);
    outIndexes.push_back(2);
    for (int k = 3; k < size; k++)
    {
        outIndexes.push_back(k - 2);
        outIndexes.push_back(k - 1);
        outIndexes.push_back(k);
    }
}
