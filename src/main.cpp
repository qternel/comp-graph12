#include <GL/glew.h>
#include <SFML/System/Clock.hpp>
#include <SFML/Window.hpp>

#include "shaders.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <string>

namespace
{
struct Vertex
{
    // В VBO сначала идут три координаты вершины, затем три компоненты цвета.
    GLfloat position[3];
    GLfloat color[3];
};

// Три цветные вершины лежат в плоскости z = −0,3. Белая выступает к камере.
constexpr Vertex red{{-0.848528f,    0.0f,      -0.3f}, {1.0f, 0.0f, 0.0f}};
constexpr Vertex blue{{0.424264f,   0.734847f, -0.3f}, {0.0f, 0.0f, 1.0f}};
constexpr Vertex green{{ 0.424264f, -0.734847f, -0.3f}, {0.0f, 1.0f, 0.0f}};
constexpr Vertex white{{ 0.0f,       0.0f,       0.9f}, {1.0f, 1.0f, 1.0f}};

// Каждая строка задаёт одну грань. Общие вершины повторяются в VBO,
// поэтому четыре треугольника можно нарисовать одним glDrawArrays.
constexpr std::array vertices{
    red,   blue,  green,
    white, blue,  red,
    white, green, blue,
    white, red,   green,
};

GLuint compileShader(GLenum type, const char* source)
{
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled == GL_TRUE)
        return shader;

    // При ошибке GLSL выводим журнал компиляции шейдера.
    GLint logLength = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
    std::string log(logLength, '\0');
    glGetShaderInfoLog(shader, logLength, nullptr, log.data());
    std::cerr << "Shader compilation failed: " << log << '\n';
    glDeleteShader(shader);
    return 0;
}

GLuint createProgram()
{
    const GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexShaderSource);
    if (!vertexShader)
        return 0;

    const GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);
    if (!fragmentShader)
    {
        glDeleteShader(vertexShader);
        return 0;
    }

    const GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);
    // После линковки для отрисовки достаточно объекта программы.
    glDeleteShader(fragmentShader);
    glDeleteShader(vertexShader);

    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked == GL_TRUE)
        return program;

    GLint logLength = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
    std::string log(logLength, '\0');
    glGetProgramInfoLog(program, logLength, nullptr, log.data());
    std::cerr << "Shader program linking failed: " << log << '\n';
    glDeleteProgram(program);
    return 0;
}

void updateProjection(sf::Vector2u size, GLint projectionLocation)
{
    glViewport(0, 0, static_cast<GLsizei>(size.x), static_cast<GLsizei>(size.y));
    // Нулевой размер возможен при сворачивании окна.
    if (size.x == 0 || size.y == 0)
        return;

    constexpr float halfFov = 0.366519f; // 21° в радианах
    constexpr float nearPlane = 0.1f;
    constexpr float farPlane = 30.0f;
    const float scale = 1.0f / std::tan(halfFov);
    const float aspect = static_cast<float>(size.x) / static_cast<float>(size.y);
    constexpr float depth = nearPlane - farPlane;
    // Каждая строка массива записывает один столбец матрицы OpenGL.
    // Поправка по X сохраняет пропорции фигуры при изменении размера окна.
    const std::array<GLfloat, 16> projection{
        scale / aspect, 0.0f,  0.0f,                                  0.0f,
        0.0f,           scale, 0.0f,                                  0.0f,
        0.0f,           0.0f,  (farPlane + nearPlane) / depth,        -1.0f,
        0.0f,           0.0f,  (2.0f * farPlane * nearPlane) / depth, 0.0f,
    };
    glUniformMatrix4fv(projectionLocation, 1, GL_FALSE, projection.data());
}

int axisInput(sf::Keyboard::Scancode positive, sf::Keyboard::Scancode negative)
{
    // Разность даёт +1 или −1 для движения в одну сторону и 0 для покоя.
    return sf::Keyboard::isKeyPressed(positive) - sf::Keyboard::isKeyPressed(negative);
}

void renderLoop(sf::Window& window, GLuint program)
{
    using Key = sf::Keyboard::Scancode;

    glUseProgram(program);
    // Индексы uniform-переменных запрашиваем один раз после линковки.
    const GLint translationLocation = glGetUniformLocation(program, "uTranslation");
    const GLint projectionLocation = glGetUniformLocation(program, "uProjection");
    updateProjection(window.getSize(), projectionLocation);

    sf::Vector3f translation{};
    sf::Clock frameClock;
    while (true)
    {
        // События нужны для разовых действий и изменения размера окна.
        while (const auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
                return;

            if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                if (key->scancode == Key::Escape)
                    return;
                if (key->scancode == Key::R)
                    translation = {};
            }

            if (const auto* resized = event->getIf<sf::Event::Resized>())
                updateProjection(resized->size, projectionLocation);
        }

        // Шаг зависит от времени кадра. Ограничение убирает скачки после паузы.
        const float deltaTime = std::min(frameClock.restart().asSeconds(), 0.05f);
        if (window.hasFocus())
        {
            // Состояние клавиш опрашиваем каждый кадр для движения при удержании.
            const float distance = 1.6f * deltaTime;
            translation.x += distance * axisInput(Key::Right, Key::Left);
            translation.y += distance * axisInput(Key::Up, Key::Down);
            // На ближнем пределе фигура остаётся целиком перед камерой.
            translation.z = std::clamp(
                translation.z + distance * axisInput(Key::PageUp, Key::PageDown),
                -4.0f, 1.25f
            );
        }

        // Смещение общее для всех вершин. Данные в VBO загружаются один раз.
        glUniform3f(translationLocation, translation.x, translation.y, translation.z);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
        window.display();
    }
}
} // namespace

int main()
{
    // SFML создаёт окно, буфер глубины и контекст OpenGL 3.3 Core.
    sf::ContextSettings settings;
    settings.depthBits = 24;
    settings.antiAliasingLevel = 4;
    settings.majorVersion = 3;
    settings.minorVersion = 3;
    settings.attributeFlags = sf::ContextSettings::Core;

    sf::Window window(sf::VideoMode({800, 720}),
                      "Gradient tetrahedron | Arrows: X/Y | PgUp/PgDn: Z | R: Reset | Esc: Exit",
                      sf::Style::Default, sf::State::Windowed, settings);
    if (!window.isOpen() || !window.setActive())
    {
        std::cerr << "Could not activate the OpenGL window.\n";
        return 1;
    }

    // Функции OpenGL загружаем через GLEW после активации контекста.
    glewExperimental = GL_TRUE;
    const GLenum glewStatus = glewInit();
    if (glewStatus != GLEW_OK)
    {
        std::cerr << "GLEW initialization failed: " << glewGetErrorString(glewStatus) << '\n';
        return 1;
    }
    if (!GLEW_VERSION_3_3 || window.getSettings().depthBits == 0)
    {
        std::cerr << "OpenGL 3.3 and a depth buffer are required.\n";
        return 1;
    }

    const GLuint program = createProgram();
    if (!program)
        return 1;

    GLuint vao = 0;
    GLuint vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);

    // VBO хранит сами данные. VAO запоминает, как шейдер читает два атрибута.
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);
    // Позиция начинается в первом байте, а цвет идёт после неё.
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, color)));
    glEnableVertexAttribArray(1);

    // Проверка глубины оставляет видимой ближайшую к камере грань в каждом пикселе.
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    window.setVerticalSyncEnabled(true);
    renderLoop(window, program);

    // Освобождаем ресурсы, пока контекст окна ещё активен.
    glUseProgram(0);
    glDeleteProgram(program);
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
}
