#include "Quaternion.h"
#include "MathFunction.h"
#include <cmath>

namespace F9Engine {

Quaternion operator-(const Quaternion q)
{
    return { -q.x, -q.y, -q.z, -q.w };

}
Quaternion operator*(const Quaternion& q1, const Quaternion& q2)
{
    return Multiply(q1, q2);
}
Quaternion Multiply(const Quaternion& lhs, const Quaternion& rhs)
{
    Quaternion result_;
    result_.w = (lhs.w * rhs.w) - (lhs.x * rhs.x) - (lhs.y * rhs.y) - (lhs.z * rhs.z);
    result_.x = (lhs.y * rhs.z) - (lhs.z * rhs.y) + (lhs.x * rhs.w) + (lhs.w * rhs.x);
    result_.y = (lhs.z * rhs.x) - (lhs.x * rhs.z) + (lhs.y * rhs.w) + (lhs.w * rhs.y);
    result_.z = (lhs.x * rhs.y) - (lhs.y * rhs.x) + (lhs.z * rhs.w) + (lhs.w * rhs.z);
    return result_;
}

Quaternion identityQuaternion()
{
    Quaternion result_;

    result_.w = 1.0f;
    result_.x = 0.0f;
    result_.y = 0.0f;
    result_.z = 0.0f;

    return result_;
}

Quaternion Conjugate(const Quaternion& quaternion)
{

    Quaternion result_;
    result_.w = quaternion.w;
    result_.x = -quaternion.x;
    result_.y = -quaternion.y;
    result_.z = -quaternion.z;

    return result_;
}

float Norm(const Quaternion& quaternion)
{
    return std::sqrtf(std::powf(quaternion.w, 2.0f) + std::powf(quaternion.x, 2.0f) + std::powf(quaternion.y, 2.0f) + std::powf(quaternion.z, 2.0f));
}

Quaternion Normalize(const Quaternion& quaternion)
{
    float norm = Norm(quaternion);
    Quaternion result_;
    if (norm != 0.0f) {
        result_.w = quaternion.w / norm;
        result_.x = quaternion.x / norm;
        result_.y = quaternion.y / norm;
        result_.z = quaternion.z / norm;
    } else {
        result_ = { 0.0f, 0.0f, 0.0f, 0.0f };
    }
    return result_;
}

Quaternion Inverse(const Quaternion& quaternion)
{
    float norm = Norm(quaternion);
    Quaternion conjugate = Conjugate(quaternion);
    Quaternion result_;
    result_.w = conjugate.w / std::powf(norm, 2.0f);
    result_.x = conjugate.x / std::powf(norm, 2.0f);
    result_.y = conjugate.y / std::powf(norm, 2.0f);
    result_.z = conjugate.z / std::powf(norm, 2.0f);
    return result_;
}

Quaternion EulerToQuaternion(const Vector3& euler)
{

    // 各軸の回転角を半分にする
    float x = euler.x * 0.5f;
    float y = euler.y * 0.5f;
    float z = euler.z * 0.5f;

    // 各軸のsinとcosを計算
    float cx = std::cos(x);
    float sx = std::sin(x);
    float cy = std::cos(y);
    float sy = std::sin(y);
    float cz = std::cos(z);
    float sz = std::sin(z);
   // クォータニオンを合成（ZYX順）
    Quaternion q;
    q.x = sx * cy * cz - cx * sy * sz;
    q.y = cx * sy * cz + sx * cy * sz;
    q.z = cx * cy * sz - sx * sy * cz;
    q.w = cx * cy * cz + sx * sy * sz;

    return q;
}

Vector3 QuaternionToEuler(const Quaternion& quaternion)
{

    Vector3 euler;
    float sinR_cosp = 2.0f * (quaternion.w * quaternion.x + quaternion.y * quaternion.z);
    float cosR_cosp = 1.0f - 2.0f * (quaternion.x * quaternion.x + quaternion.y * quaternion.y);
    euler.x = atan2f(sinR_cosp, cosR_cosp);
    float sinP = 2.0f * (quaternion.w * quaternion.y - quaternion.z * quaternion.x);
    if (fabsf(sinP) >= 1)
        euler.y = copysignf(3.14159265f / 2.0f, sinP); // use 90 degrees if out of range
    else
        euler.y = asinf(sinP);
    float sinY_cosp = 2.0f * (quaternion.w * quaternion.z + quaternion.x * quaternion.y);
    float cosY_cosp = 1.0f - 2.0f * (quaternion.y * quaternion.y + quaternion.z * quaternion.z);
    euler.z = atan2f(sinY_cosp, cosY_cosp);
    return euler;


}


//void QuaternionScreenPrintf(Vector2 pos, const Quaternion& quaternion, const char* label)
//{
//	Novice::ScreenPrintf(static_cast<int>(pos.x), static_cast<int>(pos.y), "%.02f", quaternion.x);
//	Novice::ScreenPrintf(static_cast<int>(pos.x + kColumnWidth), static_cast<int>(pos.y), "%.02f ", quaternion.y);
//	Novice::ScreenPrintf(static_cast<int>(pos.x + kColumnWidth * 2), static_cast<int>(pos.y), "%.02f ", quaternion.z);
//	Novice::ScreenPrintf(static_cast<int>(pos.x + kColumnWidth * 3),static_cast<int>( pos.y), "%.02f ", quaternion.w);
//	Novice::ScreenPrintf(static_cast<int>(pos.x + kColumnWidth * 4),static_cast<int>( pos.y), ":%s", label);
//}

} // namespace F9Engine
