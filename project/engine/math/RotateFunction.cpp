#include "RotateFunction.h"
#include "MathFunction.h"
#include "DrawFunction.h"
#include <numbers>
#include <cmath>

namespace F9Engine {



Quaternion MakeRotateAxisAngleQuaternion(const Vector3& axis, float angle)
{
    Quaternion result_;
    Vector3 a = Normalize(axis);


    float halfAngle = angle * 0.5f;

    // 2. sin, cosを計算
    float s = std::sinf(halfAngle);
    float c = std::cosf(halfAngle);



    result_.x = s * a.x;
    result_.y = s * a.y;
    result_.z = s * a.z;


    result_.w = c;

    return result_;
}

Vector3 RotateVector(const Vector3& vector, const Quaternion& quaternion)
{
    Quaternion p;
    p.x = vector.x;
    p.y = vector.y;
    p.z = vector.z;
    p.w = 0.0f;

    Quaternion qInverse = Conjugate(quaternion);


    Quaternion temp = Multiply(quaternion, p);


    Quaternion resultQ = Multiply(temp, qInverse);


    Vector3 resultV;
    resultV.x = resultQ.x;
    resultV.y = resultQ.y;
    resultV.z = resultQ.z;

    return resultV;

}

Matrix4x4 MakeRotateMatrix(const Quaternion& q)
{
    Matrix4x4 result_;

    result_.m[0][0] = powf(q.w, 2) + powf(q.x, 2) - powf(q.y, 2) - powf(q.z, 2);
    result_.m[0][1] = 2 * (q.x * q.y + q.w * q.z);
    result_.m[0][2] = 2 * (q.x * q.z - q.w * q.y);
    result_.m[0][3] = 0;

    result_.m[1][0] = 2 * (q.x * q.y - q.w * q.z);
    result_.m[1][1] = powf(q.w, 2) - powf(q.x, 2) + powf(q.y, 2) - powf(q.z, 2);
    result_.m[1][2] = 2 * (q.y * q.z + q.w * q.x);
    result_.m[1][3] = 0;

    result_.m[2][0] = 2 * (q.x * q.z + q.w * q.y);
    result_.m[2][1] = 2 * (q.y * q.z - q.w * q.x);
    result_.m[2][2] = powf(q.w, 2) - powf(q.x, 2) - powf(q.y, 2) + powf(q.z, 2);
    result_.m[2][3] = 0;

    result_.m[3][0] = 0;
    result_.m[3][1] = 0;
    result_.m[3][2] = 0;
    result_.m[3][3] = 1;

    return result_;
}

Matrix4x4 MakeRotateAxisAngle(const Vector3& axis, float angle)
{
    Vector3 a = Normalize(axis);
    float x = a.x, y = a.y, z = a.z;

    float c = std::cos(angle);
    float s = std::sin(angle);
    float t = 1.0f - c;

    Matrix4x4 m{};

    m.m[0][0] = t * x * x + c;
    m.m[0][1] = t * x * y - s * z;
    m.m[0][2] = t * x * z + s * y;
    m.m[0][3] = 0;

    m.m[1][0] = t * x * y + s * z;
    m.m[1][1] = t * y * y + c;
    m.m[1][2] = t * y * z - s * x;
    m.m[1][3] = 0;

    m.m[2][0] = t * x * z - s * y;
    m.m[2][1] = t * y * z + s * x;
    m.m[2][2] = t * z * z + c;
    m.m[2][3] = 0;

    m.m[3][0] = 0;
    m.m[3][1] = 0;
    m.m[3][2] = 0;
    m.m[3][3] = 1;

    return m;
}

Matrix4x4 DirectionToDirection(const Vector3& from, const Vector3& to)
{
    // 安全のためまず正規化
    Vector3 f = Normalize(from);
    Vector3 t = Normalize(to);

    float c = Dot(f, t);
    float s = Length(Cross(f, t));

    // 完全に同方向 (0度)
    if (c > 0.9999f) {
        return Makeidentity4x4();
    }

    // 完全に反対方向 (180度)
    if (c < -0.9999f) {
        // from に直交する安定した軸を生成
        Vector3 ortho =
            (std::abs(f.x) > std::abs(f.z)) ?
            Vector3{ -f.y, f.x, 0.0f } :
            Vector3{ 0.0f, -f.z, f.y };

        ortho = Normalize(ortho);
        return MakeRotateAxisAngle(ortho, std::numbers::pi_v<float>);
    }

    // 一般ケース: 軸 = f × t
    Vector3 axis = Normalize(Cross(f, t));

    // 角度 = atan2(|f×t|, dot(f,t))
    float angle = std::atan2(s, c);

    return MakeRotateAxisAngle(axis, angle);
}

Quaternion Slerp(const Quaternion& q0, const Quaternion& q1, float t)
{

    float dot = q0.x * q1.x + q0.y * q1.y + q0.z * q1.z + q0.w * q1.w;
    Quaternion targetQ0 = q0;
    if (dot < 0.0f)
    {
        targetQ0 = -targetQ0;
        dot = -dot;
    }
    float theta = std::acosf(dot);
    Quaternion result_{};

    if (std::abs(theta) < 1.0e-5f) {
        result_.x = (1.0f - t) * targetQ0.x + t * q1.x;
        result_.y = (1.0f - t) * targetQ0.y + t * q1.y;
        result_.z = (1.0f - t) * targetQ0.z + t * q1.z;
        result_.w = (1.0f - t) * targetQ0.w + t * q1.w;
    } else
    {
        float scale0 = std::sinf((1.0f - t) * theta) / std::sinf(theta);
        float scale1 = std::sinf(t * theta) / std::sinf(theta);


        result_.x = scale0 * targetQ0.x + scale1 * q1.x;
        result_.y = scale0 * targetQ0.y + scale1 * q1.y;
        result_.z = scale0 * targetQ0.z + scale1 * q1.z;
        result_.w = scale0 * targetQ0.w + scale1 * q1.w;
    }
    return result_;
}
/*Vector3 RotateVector(const Vector3& vector, const Quaternion& quaternion)
{
    // 1. ベクトルをクォータニオン形式 (x, y, z, 0) に変換
    Quaternion p;
    p.x = vector.x;
    p.y = vector.y;
    p.z = vector.z;
    p.w = 0.0f;

    // 2. 共役クォータニオンを求める
    Quaternion qInverse = Conjugate(quaternion);

    // 3. q * p * q^-1 の計算を行う
    Quaternion temp = Multiply(quaternion, p);
    Quaternion resultQ = Multiply(temp, qInverse);

    // 4. 結果の虚部 (x, y, z) を Vector3 として返す
    Vector3 resultV;
    resultV.x = resultQ.x;
    resultV.y = resultQ.y;
    resultV.z = resultQ.z;
    return resultV;
}*/

} // namespace F9Engine
