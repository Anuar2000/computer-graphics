// =====================================================================
//  КОМПЬЮТЕРЛІК ГРАФИКА — бір файлдық жоба
//
//  Бұл файл семестр бойы өседі. Әр аптада жаңа бөлік қосылады,
//  ескісі орнында қалады. Аптаның соңында:
//
//      git add week13/ && git commit -m "week13: ..." && git tag week13 && git push --tags
//
//  Қазіргі күйі: 13-АПТА — нормальдар, Ламберт заңы, ambient + diffuse, нормаль матрицасы
// =====================================================================

#include <glad/gl.h>      // МІНДЕТТІ: glad әрқашан GLFW-дан БҰРЫН
#include <GLFW/glfw3.h>

// 6-апта: GLM
#include <glm/glm.hpp>                    // mat4, vec3 типтері
#include <glm/gtc/matrix_transform.hpp>   // translate, rotate, scale, perspective, lookAt
#include <glm/gtc/type_ptr.hpp>           // value_ptr

// 11-апта: суретті файлдан жүктеу
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>

// ---------------------------------------------------------------------
//  Баптаулар
// ---------------------------------------------------------------------
// 7-апта: терезе өлшемі жаһандық айнымалы — aspect осыдан есептеледі
int gWidth  = 1280;
int gHeight = 720;

bool g_wireframe = false;  // Tab — wireframe

// --- Камера (9-апта) ---
glm::vec3 camPos   = glm::vec3(0.0f, 0.0f,  3.0f);
glm::vec3 camFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 camUp    = glm::vec3(0.0f, 1.0f,  0.0f);

// --- Тінтуір (10-апта) ---
float yaw   = -90.0f;
float pitch =   0.0f;
float lastX = 640.0f;
float lastY = 360.0f;
bool  firstMouse = true;
bool  invertY    = false;   // I — invert Y

// --- Проекция (10-апта) ---
float fov = 45.0f;

// --- 13-апта: жарық ---
const glm::vec3 LIGHT_START(1.2f, 1.0f, 2.0f);   // базалық бөлімдегі жарық көзі
glm::vec3 g_lightPos = LIGHT_START;               // қозғалмайтын жарық (← → ↑ ↓ PgUp PgDn)
float ambientStrength = 0.1f;                     // 4-тапсырма: O / L, 0.0 … 0.5
float g_savedAmbient  = 0.1f;                     // 2-тапсырмадан шыққанда қайтару үшін

bool g_orbit        = false;  // 1 — жарық куб айналасында шеңбермен жүреді (1-тапсырма)
bool g_noMax        = false;  // 2 — max(..., 0.0) жоқ, ambient = 0.4 (2-тапсырма)
bool g_task3        = false;  // 3 — бірінші куб: scale(1, 2.5, 1) * rotate(45°, z) (3-тапсырма)
bool g_normalWrong  = false;  // N — A нұсқасы: mat3(model), normalMatrix-тің орнына (3-тапсырма)
bool g_gouraud      = false;  // 5 — жарық төбелік шейдерде (Гуро) (5-тапсырма)
bool g_directional  = false;  // 6 — бағытталған жарық, күн (қосымша Қ2)
bool g_colorLight   = false;  // 7 — түрлі-түсті жарық (қосымша Қ3)
bool g_twoLights    = false;  // 8 — екі жарық көзі: қызыл мен көк (қосымша Қ4)
bool g_paused       = false;  // P — кубтардың айналуын тоқтату (скриншот үшін)
float animTime      = 0.0f;   // кубтар айналатын «уақыт», P басылғанда тоқтайды

// ---------------------------------------------------------------------
//  Шейдерлер
// ---------------------------------------------------------------------

// === 13-АПТА, 3-қадам: төбелік шейдер — FragPos (дүниелік) пен Normal шығады ===
const char* vertexSrc = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec3 aNormal;

out vec3 FragPos;
out vec3 Normal;
out vec2 vTexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat3 normalMatrix;

void main() {
    FragPos     = vec3(model * vec4(aPos, 1.0));       // тек model — дүниелік кеңістік
    Normal      = normalMatrix * aNormal;
    vTexCoord   = aTexCoord;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

// === 13-АПТА, 4-қадам: фрагмент шейдері — ambient + diffuse (Фонг шейдингі) ===
const char* fragmentSrc = R"(
#version 330 core
in vec3 FragPos;
in vec3 Normal;
in vec2 vTexCoord;

out vec4 FragColor;

uniform sampler2D ourTexture;
uniform vec3  lightPos;
uniform vec3  lightColor;
uniform float ambientStrength;   // 4-тапсырма: O / L

uniform int   uNoMax;            // 2-тапсырма: 1 — max(..., 0.0) жоқ (әдейі қате)
uniform int   uDirectional;      // Қ2: 1 — бағытталған жарық
uniform vec3  lightDirection;    // Қ2: жарық қайда қарай түседі, мысалы (-0.2, -1.0, -0.3)
uniform int   uTwoLights;        // Қ4: 1 — екінші жарық көзі бар
uniform vec3  light2Pos;
uniform vec3  light2Color;

void main() {
    vec3 norm = normalize(Normal);   // интерполяция ұзындықты бұзады — қайта нормалаймыз

    // L — беттен жарық көзіне қарай
    vec3 lightDir;
    if (uDirectional == 1) lightDir = normalize(-lightDirection);     // күн: FragPos керек емес
    else                   lightDir = normalize(lightPos - FragPos);  // нүктелік көз

    float d = dot(norm, lightDir);              // cos θ
    if (uNoMax == 0) d = max(d, 0.0);           // теріс мәнді кесеміз

    vec3 ambient = ambientStrength * lightColor;
    vec3 diffuse = d * lightColor;
    vec3 result  = ambient + diffuse;

    if (uTwoLights == 1) {
        vec3 l2 = normalize(light2Pos - FragPos);
        result += max(dot(norm, l2), 0.0) * light2Color;   // ambient + diffuse1 + diffuse2
    }

    FragColor = vec4(result, 1.0) * texture(ourTexture, vTexCoord);
}
)";

// === 13-АПТА, 5-тапсырма: Гуро — жарық төбелік шейдерде, 36 рет қана ===
const char* gouraudVertexSrc = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec3 aNormal;

out vec3 LightResult;
out vec2 vTexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat3 normalMatrix;
uniform vec3  lightPos;
uniform vec3  lightColor;
uniform float ambientStrength;

void main() {
    vec3 FragPos  = vec3(model * vec4(aPos, 1.0));
    vec3 norm     = normalize(normalMatrix * aNormal);
    vec3 lightDir = normalize(lightPos - FragPos);
    LightResult   = ambientStrength * lightColor
                  + max(dot(norm, lightDir), 0.0) * lightColor;

    vTexCoord   = aTexCoord;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

const char* gouraudFragmentSrc = R"(
#version 330 core
in vec3 LightResult;
in vec2 vTexCoord;
out vec4 FragColor;
uniform sampler2D ourTexture;
void main() {
    FragColor = vec4(LightResult, 1.0) * texture(ourTexture, vTexCoord);   // тек көбейтеді
}
)";

// === Қ1: жарық көзін көрсету — өте қарапайым шейдер ===
const char* lampVertexSrc = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
void main() {
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
)";

const char* lampFragmentSrc = R"(
#version 330 core
out vec4 FragColor;
uniform vec3 lampColor;   // ақ жарықта vec4(1.0), түрлі-түсті жарықта — сол түс
void main() {
    FragColor = vec4(lampColor, 1.0);
}
)";

// ---------------------------------------------------------------------
//  Терезе өлшемі өзгергенде шақырылады
// ---------------------------------------------------------------------
void framebuffer_size_callback(GLFWwindow*, int width, int height) {
    gWidth  = width;
    gHeight = height;
    glViewport(0, 0, width, height);
}

// ---------------------------------------------------------------------
//  10-апта: тінтуір — yaw/pitch-тен camFront
// ---------------------------------------------------------------------
void mouse_callback(GLFWwindow* window, double xpos, double ypos) {  // xpos, ypos: курсордың пиксельдегі орны
    if (firstMouse) {
        lastX = (float)xpos;
        lastY = (float)ypos;
        firstMouse = false;
    }

    float xoffset = (float)xpos - lastX;
    float yoffset = lastY - (float)ypos;
    if (invertY) yoffset = -yoffset;
    lastX = (float)xpos;
    lastY = (float)ypos;

    const float sensitivity = 0.1f;
    yaw   += xoffset * sensitivity;
    pitch += yoffset * sensitivity;

    if (pitch >  89.0f) pitch =  89.0f;
    if (pitch < -89.0f) pitch = -89.0f;
    if (yaw >  360.0f) yaw -= 360.0f;
    if (yaw < -360.0f) yaw += 360.0f;

    glm::vec3 dir;
    dir.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    dir.y = sin(glm::radians(pitch));
    dir.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    camFront = glm::normalize(dir);
}

// ---------------------------------------------------------------------
//  10-апта: дөңгелек — fov
// ---------------------------------------------------------------------
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {  // yoffset: дөңгелек бағыты (+1 / -1)
    fov -= (float)yoffset;
    if (fov <  1.0f) fov =  1.0f;
    if (fov > 90.0f) fov = 90.0f;
}

// ---------------------------------------------------------------------
//  11-апта: суретті жүктеп, текстура объектісін жасау. Қайтарады: текстураның ID-сі
// ---------------------------------------------------------------------
unsigned int loadTexture(const char* path) {  // path: суреттің толық жолы
    unsigned int id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_set_flip_vertically_on_load(true);

    int w, h, n;   // ені, биіктігі, арна саны
    unsigned char* data = stbi_load(path, &w, &h, &n, 0);
    if (data) {
        GLenum fmt = (n == 4) ? GL_RGBA : GL_RGB;
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        std::cout << path << " " << w << "x" << h << " арна: " << n << std::endl;
    } else {
        std::cerr << "Сурет жүктелмеді: " << path << std::endl;
    }
    stbi_image_free(data);
    return id;
}

// ---------------------------------------------------------------------
//  Шейдер бағдарламасын құрастыру. Қате болса, журналын консольге шығарады
//  (13-аптада үш бағдарлама — қатені бірден көру үшін)
// ---------------------------------------------------------------------
unsigned int compileShader(GLenum type, const char* src, const char* name) {  // name: консольге шығатын атау
    unsigned int s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    int ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::cerr << "Шейдер компиляцияланбады (" << name << "):\n" << log << std::endl;
    }
    return s;
}

unsigned int createProgram(const char* vsSrc, const char* fsSrc, const char* name) {
    unsigned int vs = compileShader(GL_VERTEX_SHADER,   vsSrc, name);
    unsigned int fs = compileShader(GL_FRAGMENT_SHADER, fsSrc, name);
    unsigned int prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    int ok;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
        std::cerr << "Бағдарлама байланыспады (" << name << "):\n" << log << std::endl;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

// Uniform-ды атымен жазу. Бағдарламада ондай uniform жоқ болса, орны -1 — OpenGL оны елемейді
void setMat4 (unsigned int p, const char* n, const glm::mat4& m) { glUniformMatrix4fv(glGetUniformLocation(p, n), 1, GL_FALSE, glm::value_ptr(m)); }
void setMat3 (unsigned int p, const char* n, const glm::mat3& m) { glUniformMatrix3fv(glGetUniformLocation(p, n), 1, GL_FALSE, glm::value_ptr(m)); }
void setVec3 (unsigned int p, const char* n, const glm::vec3& v) { glUniform3fv(glGetUniformLocation(p, n), 1, glm::value_ptr(v)); }
void setFloat(unsigned int p, const char* n, float v)            { glUniform1f(glGetUniformLocation(p, n), v); }
void setInt  (unsigned int p, const char* n, int v)              { glUniform1i(glGetUniformLocation(p, n), v); }

// ---------------------------------------------------------------------
//  3-тапсырма: оң жақтың нормалі (1, 0, 0) екі нұсқада — қолмен есептеуді тексеру
// ---------------------------------------------------------------------
void printTask3Normals() {
    glm::mat4 m = glm::mat4(1.0f);
    m = glm::scale (m, glm::vec3(1.0f, 2.5f, 1.0f));
    m = glm::rotate(m, glm::radians(45.0f), glm::vec3(0.0f, 0.0f, 1.0f));

    glm::vec3 n(1.0f, 0.0f, 0.0f);
    glm::vec3 a = glm::normalize(glm::mat3(m) * n);                                  // А — қате
    glm::vec3 b = glm::normalize(glm::transpose(glm::inverse(glm::mat3(m))) * n);   // Б — дұрыс
    float angle = glm::degrees(std::acos(glm::clamp(glm::dot(a, b), -1.0f, 1.0f)));

    std::printf("3-тапсырма, (1, 0, 0): А = (%.3f, %.3f, %.3f)   Б = (%.3f, %.3f, %.3f)   арасы %.1f град\n",
                a.x, a.y, a.z, b.x, b.y, b.z, angle);
}

// ---------------------------------------------------------------------
//  Перне бір рет басылғанын тексеру (басып тұрғанда қайталанбайды)
// ---------------------------------------------------------------------
bool keyPressedOnce(GLFWwindow* window, int key, bool& wasPressed) {  // wasPressed: алдыңғы кадрдағы күй
    bool pressed = glfwGetKey(window, key) == GLFW_PRESS;
    bool once = pressed && !wasPressed;
    wasPressed = pressed;
    return once;
}

// ---------------------------------------------------------------------
//  Пернетақтаны өңдеу. dt — алдыңғы кадрдан бергі секунд
// ---------------------------------------------------------------------
void processInput(GLFWwindow* window, float dt) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, true);
    }

    // 9-апта: WASD, Space/Shift, Ctrl — жүгіру
    float camSpeed = 2.5f * dt;
    if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) camSpeed *= 2.0f;

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) camPos += camSpeed * camFront;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) camPos -= camSpeed * camFront;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camPos -= glm::normalize(glm::cross(camFront, camUp)) * camSpeed;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camPos += glm::normalize(glm::cross(camFront, camUp)) * camSpeed;
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
        camPos += camSpeed * glm::vec3(0.0f, 1.0f, 0.0f);
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
        camPos -= camSpeed * glm::vec3(0.0f, 1.0f, 0.0f);

    // 4-тапсырма: O / L — ambient. Үздіксіз әрекет, сондықтан dt-ға көбейтеміз (4-апта)
    if (glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS) ambientStrength += 0.3f * dt;
    if (glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS) ambientStrength -= 0.3f * dt;
    if (ambientStrength < 0.0f) ambientStrength = 0.0f;
    if (ambientStrength > 0.5f) ambientStrength = 0.5f;

    // Қозғалмайтын жарық көзін жылжыту: ← → (x), ↑ ↓ (z), PgUp / PgDn (y)
    float lightSpeed = 1.5f * dt;
    if (glfwGetKey(window, GLFW_KEY_LEFT)      == GLFW_PRESS) g_lightPos.x -= lightSpeed;
    if (glfwGetKey(window, GLFW_KEY_RIGHT)     == GLFW_PRESS) g_lightPos.x += lightSpeed;
    if (glfwGetKey(window, GLFW_KEY_UP)        == GLFW_PRESS) g_lightPos.z -= lightSpeed;
    if (glfwGetKey(window, GLFW_KEY_DOWN)      == GLFW_PRESS) g_lightPos.z += lightSpeed;
    if (glfwGetKey(window, GLFW_KEY_PAGE_UP)   == GLFW_PRESS) g_lightPos.y += lightSpeed;
    if (glfwGetKey(window, GLFW_KEY_PAGE_DOWN) == GLFW_PRESS) g_lightPos.y -= lightSpeed;
    // C — 5-тапсырмадағы орын: жақтың ортасына жақын
    if (glfwGetKey(window, GLFW_KEY_C) == GLFW_PRESS) g_lightPos = glm::vec3(0.0f, 0.0f, 1.2f);

    // 1-тапсырма: жарық көзі орбитада
    static bool k1 = false;
    if (keyPressedOnce(window, GLFW_KEY_1, k1)) g_orbit = !g_orbit;

    // 2-тапсырма: max жоқ. Айырмашылық көріну үшін ambient уақытша 0.4
    static bool k2 = false;
    if (keyPressedOnce(window, GLFW_KEY_2, k2)) {
        g_noMax = !g_noMax;
        if (g_noMax) { g_savedAmbient = ambientStrength; ambientStrength = 0.4f; }
        else         { ambientStrength = g_savedAmbient; }
    }

    // 3-тапсырма: созылған куб; N — А / Б нұсқасы
    static bool k3 = false, kN = false;
    if (keyPressedOnce(window, GLFW_KEY_3, k3)) {
        g_task3 = !g_task3;
        if (g_task3) printTask3Normals();
    }
    if (keyPressedOnce(window, GLFW_KEY_N, kN)) {
        g_normalWrong = !g_normalWrong;
        std::cout << (g_normalWrong ? "Нормаль: А — mat3(model) (қате)\n"
                                    : "Нормаль: Б — transpose(inverse(model)) (дұрыс)\n");
    }

    // 5-тапсырма: Гуро ↔ Фонг
    static bool k5 = false;
    if (keyPressedOnce(window, GLFW_KEY_5, k5)) g_gouraud = !g_gouraud;

    // Қосымша: 6 — бағытталған, 7 — түрлі-түсті, 8 — екі көз
    static bool k6 = false, k7 = false, k8 = false;
    if (keyPressedOnce(window, GLFW_KEY_6, k6)) g_directional = !g_directional;
    if (keyPressedOnce(window, GLFW_KEY_7, k7)) g_colorLight  = !g_colorLight;
    if (keyPressedOnce(window, GLFW_KEY_8, k8)) g_twoLights   = !g_twoLights;

    // P — кубтарды тоқтату
    static bool kP = false;
    if (keyPressedOnce(window, GLFW_KEY_P, kP)) g_paused = !g_paused;

    // 10-апта: I — invert Y
    static bool iWas = false;
    if (keyPressedOnce(window, GLFW_KEY_I, iWas)) invertY = !invertY;

    // R — бастапқы күй (кубтар да бастапқы бұрышқа: animTime = 0)
    if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS) {
        camPos   = glm::vec3(0.0f, 0.0f,  3.0f);
        camFront = glm::vec3(0.0f, 0.0f, -1.0f);
        yaw = -90.0f;  pitch = 0.0f;  fov = 45.0f;
        g_lightPos = LIGHT_START;
        ambientStrength = 0.1f;
        animTime = 0.0f;
    }

    // Tab — wireframe
    static bool tabWas = false;
    if (keyPressedOnce(window, GLFW_KEY_TAB, tabWas)) {
        g_wireframe = !g_wireframe;
        glPolygonMode(GL_FRONT_AND_BACK, g_wireframe ? GL_LINE : GL_FILL);
    }
}

// =====================================================================
//  MAIN
// =====================================================================
int main() {

    // -----------------------------------------------------------------
    //  1. GLFW-ны іске қосу
    // -----------------------------------------------------------------
    if (!glfwInit()) {
        std::cerr << "GLFW іске қосылмады\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif

    // -----------------------------------------------------------------
    //  2. Терезе жасау
    // -----------------------------------------------------------------
    GLFWwindow* window = glfwCreateWindow(gWidth, gHeight,
                                          "13-апта: жарықтандыру негіздері",
                                          nullptr, nullptr);
    if (!window) {
        std::cerr << "Терезе жасалмады. Видеокарта OpenGL 3.3-ті "
                     "қолдамауы мүмкін.\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSwapInterval(0);   // 1-апта: VSync өшірулі

    // -----------------------------------------------------------------
    //  3. GLAD: OpenGL функцияларын жүктеу (контекст белсенді болғаннан КЕЙІН)
    // -----------------------------------------------------------------
    if (gladLoadGL(glfwGetProcAddress) == 0) {
        std::cerr << "GLAD жүктелмеді\n";
        glfwTerminate();
        return -1;
    }

    // 10-апта: курсорды ұстау
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);

    glfwGetFramebufferSize(window, &gWidth, &gHeight);

    std::cout << "OpenGL: " << glGetString(GL_VERSION) << "\n";
    std::cout << "GPU:    " << glGetString(GL_RENDERER) << "\n";

    std::cout << "Басқару: 1 - жарық орбитада, 2 - max жоқ, 3 - созылған куб, N - А/Б нормаль,\n"
                 "         O/L - ambient, 5 - Гуро/Фонг, 6 - күн, 7 - түрлі-түсті, 8 - екі көз,\n"
                 "         стрелкалар/PgUp/PgDn - жарықты жылжыту, C - жарық (0, 0, 1.2), P - пауза,\n"
                 "         тінтуір/дөңгелек/WASD - камера, R - бастапқы күй, Esc - шығу\n";

    // === 8-АПТА: тереңдік тесті мен culling ===
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);


    // === 13-АПТА, 1-қадам: куб — 36 вершина, әрқайсысы 8 float (позиция + UV + нормаль) ===
    float vertices[] = {
        //   поз                     UV            нормаль
        // артқы жақ (z = -0.5) — нормаль (0, 0, -1)
         0.5f, -0.5f, -0.5f,   0.0f, 0.0f,   0.0f,  0.0f, -1.0f,
        -0.5f, -0.5f, -0.5f,   1.0f, 0.0f,   0.0f,  0.0f, -1.0f,
        -0.5f,  0.5f, -0.5f,   1.0f, 1.0f,   0.0f,  0.0f, -1.0f,
        -0.5f,  0.5f, -0.5f,   1.0f, 1.0f,   0.0f,  0.0f, -1.0f,
         0.5f,  0.5f, -0.5f,   0.0f, 1.0f,   0.0f,  0.0f, -1.0f,
         0.5f, -0.5f, -0.5f,   0.0f, 0.0f,   0.0f,  0.0f, -1.0f,

        // алдыңғы жақ (z = +0.5) — нормаль (0, 0, 1)
        -0.5f, -0.5f,  0.5f,   0.0f, 0.0f,   0.0f,  0.0f,  1.0f,
         0.5f, -0.5f,  0.5f,   1.0f, 0.0f,   0.0f,  0.0f,  1.0f,
         0.5f,  0.5f,  0.5f,   1.0f, 1.0f,   0.0f,  0.0f,  1.0f,
         0.5f,  0.5f,  0.5f,   1.0f, 1.0f,   0.0f,  0.0f,  1.0f,
        -0.5f,  0.5f,  0.5f,   0.0f, 1.0f,   0.0f,  0.0f,  1.0f,
        -0.5f, -0.5f,  0.5f,   0.0f, 0.0f,   0.0f,  0.0f,  1.0f,

        // сол жақ (x = -0.5) — нормаль (-1, 0, 0)
        -0.5f, -0.5f, -0.5f,   0.0f, 0.0f,  -1.0f,  0.0f,  0.0f,
        -0.5f, -0.5f,  0.5f,   1.0f, 0.0f,  -1.0f,  0.0f,  0.0f,
        -0.5f,  0.5f,  0.5f,   1.0f, 1.0f,  -1.0f,  0.0f,  0.0f,
        -0.5f,  0.5f,  0.5f,   1.0f, 1.0f,  -1.0f,  0.0f,  0.0f,
        -0.5f,  0.5f, -0.5f,   0.0f, 1.0f,  -1.0f,  0.0f,  0.0f,
        -0.5f, -0.5f, -0.5f,   0.0f, 0.0f,  -1.0f,  0.0f,  0.0f,

        // оң жақ (x = +0.5) — нормаль (1, 0, 0)
         0.5f, -0.5f,  0.5f,   0.0f, 0.0f,   1.0f,  0.0f,  0.0f,
         0.5f, -0.5f, -0.5f,   1.0f, 0.0f,   1.0f,  0.0f,  0.0f,
         0.5f,  0.5f, -0.5f,   1.0f, 1.0f,   1.0f,  0.0f,  0.0f,
         0.5f,  0.5f, -0.5f,   1.0f, 1.0f,   1.0f,  0.0f,  0.0f,
         0.5f,  0.5f,  0.5f,   0.0f, 1.0f,   1.0f,  0.0f,  0.0f,
         0.5f, -0.5f,  0.5f,   0.0f, 0.0f,   1.0f,  0.0f,  0.0f,

        // астыңғы жақ (y = -0.5) — нормаль (0, -1, 0)
        -0.5f, -0.5f, -0.5f,   0.0f, 0.0f,   0.0f, -1.0f,  0.0f,
         0.5f, -0.5f, -0.5f,   1.0f, 0.0f,   0.0f, -1.0f,  0.0f,
         0.5f, -0.5f,  0.5f,   1.0f, 1.0f,   0.0f, -1.0f,  0.0f,
         0.5f, -0.5f,  0.5f,   1.0f, 1.0f,   0.0f, -1.0f,  0.0f,
        -0.5f, -0.5f,  0.5f,   0.0f, 1.0f,   0.0f, -1.0f,  0.0f,
        -0.5f, -0.5f, -0.5f,   0.0f, 0.0f,   0.0f, -1.0f,  0.0f,

        // үстіңгі жақ (y = +0.5) — нормаль (0, 1, 0)
        -0.5f,  0.5f,  0.5f,   0.0f, 0.0f,   0.0f,  1.0f,  0.0f,
         0.5f,  0.5f,  0.5f,   1.0f, 0.0f,   0.0f,  1.0f,  0.0f,
         0.5f,  0.5f, -0.5f,   1.0f, 1.0f,   0.0f,  1.0f,  0.0f,
         0.5f,  0.5f, -0.5f,   1.0f, 1.0f,   0.0f,  1.0f,  0.0f,
        -0.5f,  0.5f, -0.5f,   0.0f, 1.0f,   0.0f,  1.0f,  0.0f,
        -0.5f,  0.5f,  0.5f,   0.0f, 0.0f,   0.0f,  1.0f,  0.0f
    };

    unsigned int vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    // === 13-АПТА, 2-қадам: stride үш жерде де 8 ===
    // поз: location 0 — 3 float, ығысу 0
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    // UV: location 1 — 2 float, ығысу 3 float
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    // нормаль: location 2 — 3 float, ығысу 5 float
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(5 * sizeof(float)));
    glEnableVertexAttribArray(2);   // ұмытсаң — шейдерге нөл келеді, куб қара

    glBindVertexArray(0);

    // === Шейдер бағдарламалары: Фонг (негізгі), Гуро (5-тапсырма), шам (Қ1) ===
    unsigned int phongProg   = createProgram(vertexSrc,        fragmentSrc,        "Фонг");
    unsigned int gouraudProg = createProgram(gouraudVertexSrc, gouraudFragmentSrc, "Гуро");
    unsigned int lampProg    = createProgram(lampVertexSrc,    lampFragmentSrc,    "шам");

    // === Текстура (11-апта, өзгеріссіз) ===
    std::string texPath = std::string(ASSET_DIR) + "/container.png";
    unsigned int tex = loadTexture(texPath.c_str());

    // sampler — 0-блок, екі бағдарламаға да (glUseProgram-нан КЕЙІН)
    glUseProgram(phongProg);   setInt(phongProg,   "ourTexture", 0);
    glUseProgram(gouraudProg); setInt(gouraudProg, "ourTexture", 0);

    // === 8-АПТА: бес кубтың орындары ===
    glm::vec3 cubePositions[] = {
        glm::vec3( 0.0f,  0.0f,  0.0f),
        glm::vec3( 2.0f,  0.5f, -2.0f),
        glm::vec3(-1.8f, -0.3f, -1.0f),
        glm::vec3( 1.2f, -0.8f, -3.5f),
        glm::vec3(-2.2f,  1.0f, -4.0f)
    };

    float lastFrame = (float)glfwGetTime();


    // -----------------------------------------------------------------
    //  4. Негізгі цикл
    // -----------------------------------------------------------------
    double lastFpsTime = glfwGetTime();
    int    frameCount  = 0;

    while (!glfwWindowShouldClose(window)) {

        // 4-апта: delta time
        float frameNow = (float)glfwGetTime();
        float dt = frameNow - lastFrame;
        lastFrame = frameNow;

        processInput(window, dt);

        if (!g_paused) animTime += dt;

        // --- Экранды тазалау: жарық жақсы көрінуі үшін фон қараңғы ---
        glClearColor(0.05f, 0.05f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // === 10-апта: view мен projection ===
        glm::mat4 view = glm::lookAt(camPos, camPos + camFront, camUp);
        glm::mat4 projection = glm::perspective(glm::radians(fov),
                                                (float)gWidth / (float)gHeight, 0.1f, 100.0f);

        // === 13-АПТА: жарық көзі. 1-тапсырма: әр кадр өзгереді — uniform цикл ІШІНДЕ ===
        glm::vec3 lightPos = g_lightPos;
        if (g_orbit) {
            lightPos = glm::vec3(1.5f * sin(frameNow),
                                 1.0f,
                                 1.5f * cos(frameNow));
        }

        glm::vec3 lightColor(1.0f, 1.0f, 1.0f);
        if (g_colorLight) {   // Қ3
            lightColor = glm::vec3(sin(frameNow * 2.0f) * 0.5f + 0.5f,
                                   sin(frameNow * 0.7f) * 0.5f + 0.5f,
                                   sin(frameNow * 1.3f) * 0.5f + 0.5f);
        }

        // Қ4: екі көз — бірінші қызыл, екіншісі көк, бірінші көзге қарсы жақта
        glm::vec3 light2Pos(-lightPos.x, lightPos.y, -lightPos.z);
        glm::vec3 light2Color(0.2f, 0.3f, 1.0f);
        if (g_twoLights) lightColor = glm::vec3(1.0f, 0.2f, 0.2f);

        char buf[256];
        std::snprintf(buf, sizeof(buf),
                      "13-апта | %s | ambient=%.2f | нормаль: %s | жарық (%.2f, %.2f, %.2f)%s%s%s%s%s%s",
                      g_gouraud ? "Гуро" : "Фонг", ambientStrength,
                      g_normalWrong ? "А mat3(model)" : "Б transpose(inverse)",
                      lightPos.x, lightPos.y, lightPos.z,
                      g_orbit ? " | орбита" : "", g_noMax ? " | max жоқ" : "",
                      g_task3 ? " | созылған куб" : "", g_directional ? " | күн" : "",
                      g_twoLights ? " | екі көз" : "", g_paused ? " | пауза" : "");
        glfwSetWindowTitle(window, buf);

        // === 13-АПТА, 5-қадам: uniform-дар ===
        unsigned int shader = g_gouraud ? gouraudProg : phongProg;
        glUseProgram(shader);
        setMat4 (shader, "projection",      projection);
        setMat4 (shader, "view",            view);
        setVec3 (shader, "lightPos",        lightPos);
        setVec3 (shader, "lightColor",      lightColor);
        setFloat(shader, "ambientStrength", ambientStrength);
        // Тек Фонг бағдарламасында бар; Гуро бағдарламасында орны -1, OpenGL елемейді
        setInt  (shader, "uNoMax",          g_noMax ? 1 : 0);
        setInt  (shader, "uDirectional",    g_directional ? 1 : 0);
        setVec3 (shader, "lightDirection",  glm::vec3(-0.2f, -1.0f, -0.3f));
        setInt  (shader, "uTwoLights",      g_twoLights ? 1 : 0);
        setVec3 (shader, "light2Pos",       light2Pos);
        setVec3 (shader, "light2Color",     light2Color);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);

        glBindVertexArray(vao);

        for (int i = 0; i < 5; i++) {
            glm::mat4 model = glm::mat4(1.0f);
            if (i == 0 && g_task3) {
                // 3-тапсырма: GLM төменнен жоғары оқиды — алдымен 45° бұру, сосын y бойынша 2.5 есе созу
                model = glm::scale (model, glm::vec3(1.0f, 2.5f, 1.0f));
                model = glm::rotate(model, glm::radians(45.0f), glm::vec3(0.0f, 0.0f, 1.0f));
            } else {
                model = glm::translate(model, cubePositions[i]);
                model = glm::rotate(model, animTime * (0.5f + i * 0.3f), glm::vec3(0.3f, 1.0f, 0.0f));
            }
            setMat4(shader, "model", model);

            // Әр кубқа бөлек — әрқайсысының өз model матрицасы бар.
            // mat3, mat4 емес: нормальға жылжыту керек емес
            glm::mat3 normalMatrix = g_normalWrong
                ? glm::mat3(model)                                    // А нұсқасы — қате
                : glm::transpose(glm::inverse(glm::mat3(model)));     // Б нұсқасы — дұрыс
            setMat3(shader, "normalMatrix", normalMatrix);

            glDrawArrays(GL_TRIANGLES, 0, 36);
        }

        // === Қ1: жарық көзін кішкентай кубпен көрсету (сол VAO, басқа model) ===
        if (!g_directional) {
            glUseProgram(lampProg);
            setMat4(lampProg, "projection", projection);
            setMat4(lampProg, "view",       view);

            glm::mat4 lampModel = glm::translate(glm::mat4(1.0f), lightPos);
            lampModel = glm::scale(lampModel, glm::vec3(0.1f));
            setMat4(lampProg, "model",     lampModel);
            setVec3(lampProg, "lampColor", lightColor);
            glDrawArrays(GL_TRIANGLES, 0, 36);

            if (g_twoLights && !g_gouraud) {
                glm::mat4 lamp2 = glm::translate(glm::mat4(1.0f), light2Pos);
                lamp2 = glm::scale(lamp2, glm::vec3(0.1f));
                setMat4(lampProg, "model",     lamp2);
                setVec3(lampProg, "lampColor", light2Color);
                glDrawArrays(GL_TRIANGLES, 0, 36);
            }
        }

        glfwSwapBuffers(window);
        glfwPollEvents();

        // FPS: секундына бір рет
        ++frameCount;
        double now = glfwGetTime();
        if (now - lastFpsTime >= 1.0) {
            std::cout << "FPS: " << frameCount / (now - lastFpsTime) << "\n";
            frameCount  = 0;
            lastFpsTime = now;
        }
    }

    // -----------------------------------------------------------------
    //  5. Тазалау
    // -----------------------------------------------------------------
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    glDeleteTextures(1, &tex);
    glDeleteProgram(phongProg);
    glDeleteProgram(gouraudProg);
    glDeleteProgram(lampProg);

    glfwTerminate();
    return 0;
}
