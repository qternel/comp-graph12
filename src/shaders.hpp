#pragma once

// Вершинный шейдер читает позицию и цвет из VBO. Поворот вокруг X
// меняет пару YZ, поворот вокруг Y меняет XZ. После поворотов добавляем
// смещение из uTranslation, чтобы клавиши двигали фигуру вдоль осей сцены.
// Камера находится на z = 3,4. Матрица перспективы учитывает размер окна.
inline constexpr char vertexShaderSource[] = R"glsl(
#version 330 core

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aColor;

uniform vec3 uTranslation;
uniform mat4 uProjection;

out vec3 vColor;

void main()
{
    const float pitch = radians(-5.0);
    const float yaw = radians(8.0);
    const mat2 rotateYZ = mat2(cos(pitch), sin(pitch), -sin(pitch), cos(pitch));
    const mat2 rotateXZ = mat2(cos(yaw), -sin(yaw), sin(yaw), cos(yaw));
    vec3 position = aPosition;
    position.yz = rotateYZ * position.yz;
    position.xz = rotateXZ * position.xz;

    vec3 viewPosition = position + uTranslation - vec3(0.0, 0.0, 3.4);
    gl_Position = uProjection * vec4(viewPosition, 1.0);
    vColor = aColor;
}
)glsl";

// OpenGL интерполирует переданный vColor между вершинами каждой грани.
// Фрагментный шейдер выводит полученный RGB с полной непрозрачностью.
inline constexpr char fragmentShaderSource[] = R"glsl(
#version 330 core

in vec3 vColor;
out vec4 fragColor;

void main()
{
    fragColor = vec4(vColor, 1.0);
}
)glsl";
