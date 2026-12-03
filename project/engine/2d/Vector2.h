#pragma once

#include <cstdint>

namespace F9Engine {


struct Vector2{
    float x, y;

    Vector2 operator+(const Vector2& target);
    Vector2 operator-(const Vector2& target);
    Vector2 operator*(const Vector2& target);
    Vector2 operator/(const Vector2& target);
    Vector2 operator+=(const Vector2& target);
    Vector2 operator-=(const Vector2& target);
    Vector2 operator*=(const Vector2& target);
    Vector2 operator/=(const Vector2& target);
    Vector2 operator*(const float& target);
    Vector2 operator*=(const float& target);
    bool operator==(const Vector2& target);
    bool operator!=(const Vector2& target);
};
struct int2
{
    int x, y;


    int2 operator+(const int2& target);
    int2 operator-(const int2& target);
    int2 operator*(const int2& target);
    int2 operator/(const int2& target);
    int2 operator+=(const int2& target);
    int2 operator-=(const int2& target);
    int2 operator*=(const int2& target);
    int2 operator/=(const int2& target);
    int2 operator*(const int& target);
    int2 operator*=(const int& target);
    bool operator==(const int2& target);
    bool operator!=(const int2& target);

};

} // namespace F9Engine
