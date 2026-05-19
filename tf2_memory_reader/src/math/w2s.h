#pragma once
#include "vector.h"

struct ViewMatrix {
    float matrix[16];
};

inline bool WorldToScreen(const Vector3& pos, Vector2& screen, const ViewMatrix& matrix, int windowWidth, int windowHeight) {
    // Multiply pos by view matrix
    float clipCoordsX = pos.x * matrix.matrix[0] + pos.y * matrix.matrix[1] + pos.z * matrix.matrix[2] + matrix.matrix[3];
    float clipCoordsY = pos.x * matrix.matrix[4] + pos.y * matrix.matrix[5] + pos.z * matrix.matrix[6] + matrix.matrix[7];
    // float clipCoordsZ = pos.x * matrix.matrix[8] + pos.y * matrix.matrix[9] + pos.z * matrix.matrix[10] + matrix.matrix[11];
    float clipCoordsW = pos.x * matrix.matrix[12] + pos.y * matrix.matrix[13] + pos.z * matrix.matrix[14] + matrix.matrix[15];

    if (clipCoordsW < 0.1f)
        return false;

    Vector3 ndc;
    ndc.x = clipCoordsX / clipCoordsW;
    ndc.y = clipCoordsY / clipCoordsW;
    ndc.z = 0; // Not needed for 2D W2S

    // Correct coordinate transformation logic
    screen.x = (windowWidth / 2.0f) + (windowWidth / 2.0f * ndc.x);
    screen.y = (windowHeight / 2.0f) - (windowHeight / 2.0f * ndc.y);

    return true;
}
