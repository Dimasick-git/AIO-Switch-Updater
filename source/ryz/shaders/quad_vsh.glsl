#version 460
// Ryazhenka Updater — вершины прямоугольников экрана (точки 1280x720 -> NDC). Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
layout (location = 0) in vec2 inPos;
layout (location = 1) in vec2 inUv;
layout (location = 2) in vec2 inLocal;
layout (location = 3) in vec2 inSize;
layout (location = 4) in vec4 inParam;
layout (location = 5) in vec4 inBlack;
layout (location = 6) in vec4 inWhite;
layout (location = 7) in vec4 inMul;

layout (location = 0) out vec2 vUv;
layout (location = 1) out vec2 vLocal;
layout (location = 2) flat out vec2 vSize;
layout (location = 3) flat out vec4 vParam;
layout (location = 4) flat out vec4 vBlack;
layout (location = 5) flat out vec4 vWhite;
layout (location = 6) flat out vec4 vMul;

void main() {
    gl_Position = vec4(inPos.x / 640.0 - 1.0, 1.0 - inPos.y / 360.0, 0.0, 1.0);
    vUv = inUv; vLocal = inLocal; vSize = inSize; vParam = inParam;
    vBlack = inBlack; vWhite = inWhite; vMul = inMul;
}
