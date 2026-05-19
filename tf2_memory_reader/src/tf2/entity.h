#pragma once
#include "../math/vector.h"

struct Entity {
    int health;
    int team;
    int lifeState;
    Vector3 origin;

    bool isAlive() const {
        return lifeState == 0 && health > 0;
    }
};
