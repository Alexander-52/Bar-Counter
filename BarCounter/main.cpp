#include "Model.h"
#include "func.h"
#include <cfloat>
#include <cmath>
#include <unordered_map>

#define PI 3.14159265358979323846f

const glm::mat4 WorldMatrix = glm::mat4(1.0f);

int WinWidth;
int WinHeight;

// Камера (орбита вокруг центра сцены)
glm::vec3 CamPosition;
glm::vec3 CamTarget = glm::vec3(0.0f);
bool CamMoved = false;

// ---------- Простая процедурная текстура (чекер / полосы) ----------
static GLuint CreateCheckerTexture(int size = 256, int cells = 16)
{
    std::vector<unsigned char> data(size * size * 3);
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            int cx = (x / (size / cells));
            int cy = (y / (size / cells));
            bool even = ((cx + cy) % 2) == 0;

            unsigned char c1 = even ? 220 : 120;
            unsigned char c2 = even ? 200 :  90;
            unsigned char c3 = even ? 170 :  70;

            int i = (y * size + x) * 3;
            data[i + 0] = c1;
            data[i + 1] = c2;
            data[i + 2] = c3;
        }
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, size, size, 0, GL_RGB, GL_UNSIGNED_BYTE, data.data());
    glGenerateMipmap(GL_TEXTURE_2D);

    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

static GLuint CreateMetalLikeTexture(int size = 256)
{
    std::vector<unsigned char> data(size * size * 3);
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            // лёгкая "царапина" по X
            float s = 0.5f + 0.5f * std::sin(x * 0.25f);
            unsigned char v = static_cast<unsigned char>(140 + 60 * s);

            int i = (y * size + x) * 3;
            data[i + 0] = v;
            data[i + 1] = v;
            data[i + 2] = v;
        }
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, size, size, 0, GL_RGB, GL_UNSIGNED_BYTE, data.data());
    glGenerateMipmap(GL_TEXTURE_2D);

    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

// ---------- Утилита: центрирование модели по bbox ----------
static void CenterByBBox(std::vector<glm::vec3>& verts)
{
    if (verts.empty()) return;

    glm::vec3 minV(FLT_MAX);
    glm::vec3 maxV(-FLT_MAX);

    for (const auto& v : verts)
    {
        minV.x = std::min(minV.x, v.x);
        minV.y = std::min(minV.y, v.y);
        minV.z = std::min(minV.z, v.z);

        maxV.x = std::max(maxV.x, v.x);
        maxV.y = std::max(maxV.y, v.y);
        maxV.z = std::max(maxV.z, v.z);
    }

    glm::vec3 center = (minV + maxV) * 0.5f;
    for (auto& v : verts) v -= center;
}

static void FillSolidColors(std::vector<glm::vec3>& colors, size_t count, glm::vec3 c)
{
    colors.assign(count, c);
}
static void CreatePlane(
    std::vector<glm::vec3>& verts,
    std::vector<glm::vec3>& normals,
    float width,
    float height,
    bool vertical
)
{
    float w = width * 0.5f;
    float h = height * 0.5f;

    if (!vertical)
    {
        // ----- ГОРИЗОНТАЛЬНАЯ ПЛОСКОСТЬ (ПОЛ) -----
        verts = {
            {-w, 0, -h}, { w, 0, -h}, { w, 0,  h},
            {-w, 0, -h}, { w, 0,  h}, {-w, 0,  h}
        };
        normals.assign(6, glm::vec3(0, 1, 0));
    }
    else
    {
        // ----- ВЕРТИКАЛЬНАЯ ПЛОСКОСТЬ (СТЕНА) -----
        verts = {
            {-w, -h, 0}, { w, -h, 0}, { w,  h, 0},
            {-w, -h, 0}, { w,  h, 0}, {-w,  h, 0}
        };
        normals.assign(6, glm::vec3(0, 0, 1));
    }
}
static GLuint CreateProgram(const char* vert, const char* frag)
{
    auto Compile = [](GLenum type, const char* src)->GLuint
        {
            GLuint sh = glCreateShader(type);
            glShaderSource(sh, 1, &src, NULL);
            glCompileShader(sh);

            GLint ok = 0;
            glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
            GLint logLen = 0;
            glGetShaderiv(sh, GL_INFO_LOG_LENGTH, &logLen);
            if (logLen > 1)
            {
                std::vector<char> log(logLen + 1);
                glGetShaderInfoLog(sh, logLen, NULL, log.data());
                std::cout << log.data() << std::endl;
            }
            if (!ok) std::cout << "Shader compile failed\n";
            return sh;
        };

    std::string vsText = LoadShader(vert);
    std::string fsText = LoadShader(frag);
    const char* vsSrc = vsText.c_str();
    const char* fsSrc = fsText.c_str();

    GLuint prog = glCreateProgram();
    GLuint vs = Compile(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = Compile(GL_FRAGMENT_SHADER, fsSrc);

    glAttachShader(prog, vs);
    glAttachShader(prog, fs);

    // ВАЖНО: твой VAO использует атрибут 0 для позиций,
    // а твой биндинг по имени ожидает "vertex_position"
    glBindAttribLocation(prog, 0, "vertex_position");

    glLinkProgram(prog);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    GLint logLen = 0;
    glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &logLen);
    if (logLen > 1)
    {
        std::vector<char> log(logLen + 1);
        glGetProgramInfoLog(prog, logLen, NULL, log.data());
        std::cout << log.data() << std::endl;
    }
    if (!ok) std::cout << "Program link failed\n";

    glDeleteShader(vs);
    glDeleteShader(fs);

    return prog;
}

int main()
{
    srand((unsigned)time(nullptr));
    bool pourAnimation = true;

    GLFWwindow* window = InitAll(1024, 768, false);

    if (window == nullptr)
    {
        EndAll();
        return -1;
    }

    const int SHADOW_W = 2048;
    const int SHADOW_H = 2048;

    GLuint shadowFBO = 0;
    GLuint shadowDepthTex = 0;

    glGenFramebuffers(1, &shadowFBO);
    glGenTextures(1, &shadowDepthTex);

    glBindTexture(GL_TEXTURE_2D, shadowDepthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F,
        SHADOW_W, SHADOW_H, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float border[] = { 1,1,1,1 };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowDepthTex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    GLuint depthProgram = CreateProgram("shadow_vs.glsl", "shadow_fs.glsl");

// ---------- Текстуры ----------
    GLuint texWood = LoadTexture("wood.jpg");
    GLuint texMetal = LoadTexture("metal.jpg");
    GLuint texPlastic = LoadTexture("plastik.png");
    GLuint texGlass = LoadTexture("glass.jpg");

    std::unordered_map<std::string, MeshData> parts;
    loadOBJ_ByMtl("bar.obj", parts);

    struct BarPart {
        std::string mtl;
        Model model;
    };

    std::vector<BarPart> bar;

    for (auto& it : parts)
    {
        const std::string& mtl = it.first;
        MeshData& md = it.second;

        Model m(window);

        m.load_coords(md.v.data(), md.v.size());
        m.load_normals(md.n.data(), md.n.size());
        if (!md.uv.empty())
            m.load_texcoords(md.uv.data(), md.uv.size());

        std::vector<glm::vec3> white(md.v.size(), glm::vec3(1.0f));
        m.load_colors(white.data(), white.size());

        m.load_shaders("vs.glsl", "fs.glsl");


        if (mtl == "Wood")         m.set_texture(texWood);
        else if (mtl == "Chrome")  m.set_texture(texMetal);
        else if (mtl == "Plastic") m.set_texture(texPlastic);
        else                       m.set_texture(texPlastic);

        bar.push_back({ mtl, std::move(m) });
    }


    // ---------- Загрузка 3 объектов (bar_counter + bar + capybara) ----------
    float roomW = 12.0f;   // ширина по X
    float roomD = 12.0f;   // глубина по Z
    float roomH = 4.5f;    // высота по Y
    float roomY = -0.55f;  // уровень пола (подгони под твою стойку)
    // ПОЛ
    std::vector<glm::vec3> floorVerts, floorNormals;
    CreatePlane(floorVerts, floorNormals, roomW, roomD, false);
    std::vector<glm::vec3> floorColors;
    FillSolidColors(floorColors, floorVerts.size(), glm::vec3(0.20f, 0.19f, 0.18f));
    Model floor(window);
    floor.load_coords(floorVerts.data(), floorVerts.size());
    floor.load_colors(floorColors.data(), floorColors.size());
    floor.load_normals(floorNormals.data(), floorNormals.size());
    floor.load_shaders("vs.glsl", "fs.glsl");

    // ПОТОЛОК (можно чуть светлее)
    std::vector<glm::vec3> ceilVerts, ceilNormals;
    CreatePlane(ceilVerts, ceilNormals, roomW, roomD, false);
    std::vector<glm::vec3> ceilColors;
    FillSolidColors(ceilColors, ceilVerts.size(), glm::vec3(0.75f, 0.75f, 0.78f));
    Model ceiling(window);
    ceiling.load_coords(ceilVerts.data(), ceilVerts.size());
    ceiling.load_colors(ceilColors.data(), ceilColors.size());
    ceiling.load_normals(ceilNormals.data(), ceilNormals.size());
    ceiling.load_shaders("vs.glsl", "fs.glsl");

    // СТЕНА (одна модель, отрисуем 4 раза)
    std::vector<glm::vec3> wallVerts, wallNormals;
    CreatePlane(wallVerts, wallNormals, roomW, roomH, true);
    std::vector<glm::vec3> wallColors;
    FillSolidColors(wallColors, wallVerts.size(), glm::vec3(0.72f, 0.70f, 0.67f));
    Model wall(window);
    wall.load_coords(wallVerts.data(), wallVerts.size());
    wall.load_colors(wallColors.data(), wallColors.size());
    wall.load_normals(wallNormals.data(), wallNormals.size());
    wall.load_shaders("vs.glsl", "fs.glsl");


    // 1) Барная стойка
    std::vector<glm::vec3> counterVerts;
    std::vector<glm::vec2> counterUV;
    std::vector<glm::vec3> counterNormals;

    loadOBJ("bar.obj", counterVerts, counterUV, counterNormals);
    CenterByBBox(counterVerts);

    std::vector<glm::vec3> counterColors;
    FillSolidColors(counterColors, counterVerts.size(), glm::vec3(1.0f));

    Model barCounterShadow(window);
    std::vector<glm::vec3> shVerts;
    std::vector<glm::vec2> shUV;
    std::vector<glm::vec3> shNormals;

    loadOBJ("bar_nocanopy.obj", shVerts, shUV, shNormals);
    CenterByBBox(shVerts);

    barCounterShadow.load_coords(shVerts.data(), shVerts.size());
    barCounterShadow.load_normals(shNormals.data(), shNormals.size());
    if (!shUV.empty())
        barCounterShadow.load_texcoords(shUV.data(), shUV.size());

    // ⚠️ ТОЛЬКО depth-шейдер
    barCounterShadow.load_shaders("vs_depth.glsl", "fs_depth.glsl");

    // 3) Управляемый объект (стул)
    std::vector<glm::vec3> capVerts;
    std::vector<glm::vec2> capUV;
    std::vector<glm::vec3> capNormals;

    loadOBJ("bar_stool.obj", capVerts, capUV, capNormals);
    CenterByBBox(capVerts);

    std::vector<glm::vec3> capColors;
    FillSolidColors(capColors, capVerts.size(), glm::vec3(0.65f, 0.45f, 0.25f));

    Model capybara(window);
    capybara.load_coords(capVerts.data(), capVerts.size());
    capybara.load_colors(capColors.data(), capColors.size());
    capybara.load_normals(capNormals.data(), capNormals.size());
    if (!capUV.empty()) capybara.load_texcoords(capUV.data(), capUV.size());
    capybara.load_shaders("vs.glsl", "fs.glsl");

    // ---------- БУТЫЛКА ----------
    std::vector<glm::vec3> bottleVerts;
    std::vector<glm::vec2> bottleUV;
    std::vector<glm::vec3> bottleNormals;

    loadOBJ("Wine_Bottle.obj", bottleVerts, bottleUV, bottleNormals);
    CenterByBBox(bottleVerts);

    std::vector<glm::vec3> bottleColors;
    FillSolidColors(bottleColors, bottleVerts.size(), glm::vec3(0.04f, 0.20f, 0.07f)); // dark green

    Model bottle(window);
    bottle.load_coords(bottleVerts.data(), bottleVerts.size());
    bottle.load_colors(bottleColors.data(), bottleColors.size());
    bottle.load_normals(bottleNormals.data(), bottleNormals.size());
    if (!bottleUV.empty())
        bottle.load_texcoords(bottleUV.data(), bottleUV.size());
    bottle.load_shaders("vs.glsl", "fs.glsl");

    // ---------- БОКАЛ ----------
    std::vector<glm::vec3> glassVerts;
    std::vector<glm::vec2> glassUV;
    std::vector<glm::vec3> glassNormals;

    loadOBJ("wineglass.obj", glassVerts, glassUV, glassNormals);
    CenterByBBox(glassVerts);

    std::vector<glm::vec3> glassColors;
    FillSolidColors(glassColors, glassVerts.size(), glm::vec3(1.0f));

    Model glass(window);
    glass.load_coords(glassVerts.data(), glassVerts.size());
    glass.load_colors(glassColors.data(), glassColors.size());
    glass.load_normals(glassNormals.data(), glassNormals.size());
    if (!glassUV.empty())
        glass.load_texcoords(glassUV.data(), glassUV.size());
    glass.load_shaders("vs.glsl", "fs.glsl");
    glass.set_texture(texGlass);


    // ---------- Матрицы ----------
    glm::mat4 MMatr = WorldMatrix;
    glm::mat4 VMatr = WorldMatrix;
    glm::mat4 PMatr = WorldMatrix;

    // Проекция (как в твоём проекте)
    PMatr = glm::perspective(
        glm::radians(40.0f),
        (float)WinWidth / (float)WinHeight,
        0.1f,
        100.0f
    );


    // Параметры камеры
    float camAngle = 0.0f;
    float camHeight = 1.0f;

    float camOrbitSpeed = glm::radians(25.0f);
    float camZoomSpeed = 1.0f;
    float camHeightSpeed = 1.0f;

    float camRadius = 4.2f;
    float camRadiusMin = 2.5f;
    float camRadiusMax = 6.0f;

    float camHeightMin = 0.5f;
    float camHeightMax = 4.0f;

    CamTarget = glm::vec3(0.0f);
    CamPosition = glm::vec3(camRadius * sin(camAngle), camHeight, camRadius * cos(camAngle));
    VMatr = glm::lookAt(CamPosition, CamTarget, glm::vec3(0, 1, 0));

    glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // ---------- Управление объектами ---------

    // Стул
    glm::vec3 capPos(0.0f, -0.7f, 1.2f);
    float capRotY = 0.0f;
    float capMoveSpeed = 1.2f;
    float capRotSpeed = glm::radians(90.0f);

    double lastTime = glfwGetTime();
    float pourAngle = 0.0f;
    float tiltDeg = 0.0f;


    while (!glfwWindowShouldClose(window))
    {
        double currentTime = glfwGetTime();
        float dt = float(currentTime - lastTime);
        lastTime = currentTime;

        // ---- УПРАВЛЕНИЕ КАМЕРОЙ ----
        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) { camAngle -= camOrbitSpeed * dt; CamMoved = true; }
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) { camAngle += camOrbitSpeed * dt; CamMoved = true; }
        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
        {
            camRadius -= camZoomSpeed * dt;
            if (camRadius < camRadiusMin) camRadius = camRadiusMin;
            CamMoved = true;
        }
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
        {
            camRadius += camZoomSpeed * dt;
            if (camRadius > camRadiusMax) camRadius = camRadiusMax;
            CamMoved = true;
        }
        if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS)
        {
            camHeight += camHeightSpeed * dt;
            if (camHeight > camHeightMax) camHeight = camHeightMax;
            CamMoved = true;
        }
        if (glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS)
        {
            camHeight -= camHeightSpeed * dt;
            if (camHeight < camHeightMin) camHeight = camHeightMin;
            CamMoved = true;
        }

        if (CamMoved)
        {
            CamPosition = glm::vec3(camRadius * sin(camAngle), camHeight, camRadius * cos(camAngle));
            VMatr = glm::lookAt(CamPosition, CamTarget, glm::vec3(0, 1, 0));
            CamMoved = false;
        }

        // ---- УПРАВЛЕНИЕ СТУЛОМ ----
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) capPos.z -= capMoveSpeed * dt;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) capPos.z += capMoveSpeed * dt;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) capPos.x -= capMoveSpeed * dt;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) capPos.x += capMoveSpeed * dt;
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) capRotY -= capRotSpeed * dt;
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) capRotY += capRotSpeed * dt;

        // ---- СВЕТ ----
        glm::vec3 lightPos(2.0f, 4.0f, 2.0f);
        glm::vec3 lightColor(1.0f, 1.0f, 1.0f);

        // lightSpace для теней (нужно и в shadow pass, и в обычный шейдер)
        glm::mat4 lightV = glm::lookAt(lightPos, glm::vec3(0.0f), glm::vec3(0, 1, 0));
        float orthoSize = 10.0f; // можно 7..12
        glm::mat4 lightP = glm::ortho(-orthoSize, orthoSize, -orthoSize, orthoSize, 0.1f, 50.0f);
        glm::mat4 lightSpace = lightP * lightV;

        auto ApplyLightUniforms = [&](const Model& m)
            {
                GLuint prog = m.program();
                glUseProgram(prog);

                GLint loc;
                loc = glGetUniformLocation(prog, "lightPos");
                if (loc >= 0) glUniform3fv(loc, 1, &lightPos[0]);
                loc = glGetUniformLocation(prog, "lightColor");
                if (loc >= 0) glUniform3fv(loc, 1, &lightColor[0]);
                loc = glGetUniformLocation(prog, "viewPos");
                if (loc >= 0) glUniform3fv(loc, 1, &CamPosition[0]);

                loc = glGetUniformLocation(prog, "ambientStrength");
                if (loc >= 0) glUniform1f(loc, 0.25f);
                loc = glGetUniformLocation(prog, "specStrength");
                if (loc >= 0) glUniform1f(loc, 0.45f);
                loc = glGetUniformLocation(prog, "shininess");
                if (loc >= 0) glUniform1f(loc, 32.0f);

                // shadow map
                glActiveTexture(GL_TEXTURE3);
                glBindTexture(GL_TEXTURE_2D, shadowDepthTex);
                GLint sLoc = glGetUniformLocation(prog, "shadowMap");
                if (sLoc >= 0) glUniform1i(sLoc, 3);

                // lightSpace
                sLoc = glGetUniformLocation(prog, "lightSpace");
                if (sLoc >= 0) glUniformMatrix4fv(sLoc, 1, GL_FALSE, &lightSpace[0][0]);

                glActiveTexture(GL_TEXTURE0);
            };

        // =========================================================
        // 1) СЧИТАЕМ ВСЕ МАТРИЦЫ (используем и для shadow, и для main)
        // =========================================================

        // Пол/потолок
        glm::mat4 floorM = WorldMatrix;
        floorM = glm::translate(floorM, glm::vec3(0.0f, roomY, 0.0f));

        glm::mat4 ceilM = WorldMatrix;
        ceilM = glm::translate(ceilM, glm::vec3(0.0f, roomY + roomH, 0.0f));

        // Стены
        glm::mat4 w1 = WorldMatrix;
        w1 = glm::translate(w1, glm::vec3(0.0f, roomY + roomH * 0.5f, -roomD * 0.5f));

        glm::mat4 w2 = WorldMatrix;
        w2 = glm::translate(w2, glm::vec3(0.0f, roomY + roomH * 0.5f, roomD * 0.5f));
        w2 = glm::rotate(w2, glm::radians(180.0f), glm::vec3(0, 1, 0));

        glm::mat4 w3 = WorldMatrix;
        w3 = glm::translate(w3, glm::vec3(-roomW * 0.5f, roomY + roomH * 0.5f, 0.0f));
        w3 = glm::rotate(w3, glm::radians(90.0f), glm::vec3(0, 1, 0));

        glm::mat4 w4 = WorldMatrix;
        w4 = glm::translate(w4, glm::vec3(roomW * 0.5f, roomY + roomH * 0.5f, 0.0f));
        w4 = glm::rotate(w4, glm::radians(-90.0f), glm::vec3(0, 1, 0));

        // Стойка
        glm::mat4 MMatrShadow = WorldMatrix;
       // MMatr = glm::translate(MMatr, glm::vec3(0.0f, -0.3f, 0.0f));
        MMatrShadow = glm::rotate(MMatrShadow, glm::radians(-90.0f), glm::vec3(0, 0, 1));
        MMatrShadow = glm::rotate(MMatrShadow, glm::radians(-90.0f), glm::vec3(0, 1, 0));
        MMatrShadow = glm::scale(MMatrShadow, glm::vec3(0.30f));

        // Для main pass используем тот же MMatr
        MMatr = MMatrShadow;

        // Бутылка/бокал
        float t = static_cast<float>(currentTime);
        glm::mat4 setM = WorldMatrix;
        setM = glm::translate(setM, glm::vec3(0.20f, 0.45f, 0.05f));

        float phase = fmodf(t, 6.0f);
        float tiltDeg = 0.0f;
        if (phase < 1.2f) tiltDeg = (phase / 1.2f) * 55.0f;
        else if (phase < 2.2f) tiltDeg = 55.0f;
        else if (phase < 3.4f) tiltDeg = (1.0f - (phase - 2.2f) / 1.2f) * 55.0f;
        else tiltDeg = 0.0f;

        glm::mat4 bottleM = setM;
        bottleM = glm::translate(bottleM, glm::vec3(0.00f, -0.6f, 0.3f));
        bottleM = glm::rotate(bottleM, glm::radians(90.0f), glm::vec3(0, 0, 1));
        bottleM = glm::rotate(bottleM, glm::radians(90.0f), glm::vec3(0, 1, 0));
        bottleM = glm::translate(bottleM, glm::vec3(0.0f, -0.25f, 0.0f));
        float lift = -0.12f * (tiltDeg / 55.0f);
        bottleM = glm::translate(bottleM, glm::vec3(0.0f, 0, lift));
        bottleM = glm::rotate(bottleM, glm::radians(tiltDeg), glm::vec3(1, 0, 0));
        bottleM = glm::translate(bottleM, glm::vec3(0.0f, 0.25f, 0.0f));
        bottleM = glm::scale(bottleM, glm::vec3(0.01f));

        glm::mat4 glassM = setM;
        glassM = glm::translate(glassM, glm::vec3(0.22f, -0.65f, 0.3f));
        glassM = glm::scale(glassM, glm::vec3(0.02f));

        // Стул
        glm::mat4 capM = WorldMatrix;
        capM = glm::translate(capM, glm::vec3(capPos.x + 0.3f, capPos.y + 0.35f, capPos.z - 0.45f));
        capM = glm::rotate(capM, glm::radians(180.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        capM = glm::rotate(capM, capRotY, glm::vec3(0.0f, 1.0f, 0.0f));
        capM = glm::scale(capM, glm::vec3(0.5f));

        // =========================================================
        // 2) SHADOW PASS (ВСЕГДА ПЕРВЫЙ!)
        // =========================================================
        glViewport(0, 0, SHADOW_W, SHADOW_H);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
        glClear(GL_DEPTH_BUFFER_BIT);

        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(2.0f, 4.0f);

        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);

        barCounterShadow.renderDepth(depthProgram, MMatr, lightSpace, GL_TRIANGLES);
        bottle.renderDepth(depthProgram, bottleM, lightSpace, GL_TRIANGLES);
        glass.renderDepth(depthProgram, glassM, lightSpace, GL_TRIANGLES);
        capybara.renderDepth(depthProgram, capM, lightSpace, GL_TRIANGLES);

        glCullFace(GL_BACK);

        glDisable(GL_POLYGON_OFFSET_FILL);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // =========================================================
        // 3) MAIN PASS (рисуем в окно)
        // =========================================================
        glDisable(GL_CULL_FACE);
        glViewport(0, 0, WinWidth, WinHeight);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // --- ПОЛ ---
        ApplyLightUniforms(floor);
        floor.render(floorM, VMatr, PMatr, GL_TRIANGLES);

        // --- ПОТОЛОК ---
        ApplyLightUniforms(ceiling);
        ceiling.render(ceilM, VMatr, PMatr, GL_TRIANGLES);

        // --- СТЕНЫ ---
        ApplyLightUniforms(wall);
        wall.render(w1, VMatr, PMatr, GL_TRIANGLES);
        wall.render(w2, VMatr, PMatr, GL_TRIANGLES);
        wall.render(w3, VMatr, PMatr, GL_TRIANGLES);
        wall.render(w4, VMatr, PMatr, GL_TRIANGLES);

        // --- СТОЙКА (твой multi-texture код оставляем) ---
        glm::mat4 barM = WorldMatrix;
        barM = glm::translate(barM, glm::vec3(0.0f, -0.6f, 0.0f));
        barM = glm::rotate(barM, glm::radians(-90.0f), glm::vec3(0, 0, 1));
        barM = glm::rotate(barM, glm::radians(-90.0f), glm::vec3(0, 1, 0));
        barM = glm::scale(barM, glm::vec3(0.30f));

        for (auto& p : bar)
        {
            ApplyLightUniforms(p.model);
            p.model.render(barM, VMatr, PMatr, GL_TRIANGLES);

        }

        // --- БУТЫЛКА/БОКАЛ ---
        ApplyLightUniforms(bottle);
        bottle.render(bottleM, VMatr, PMatr, GL_TRIANGLES);

        ApplyLightUniforms(glass);
        glass.render(glassM, VMatr, PMatr, GL_TRIANGLES);

        // --- СТУЛ ---
        ApplyLightUniforms(capybara);
        capybara.render(capM, VMatr, PMatr, GL_TRIANGLES);

        // выход
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        glfwPollEvents();
        glfwSwapBuffers(window);
    }


    EndAll();
    return 0;
}
