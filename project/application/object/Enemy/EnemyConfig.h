#pragma once
#include "Vector3.h"
#include <string>

/// <summary>
/// エネミーの設定パラメータ・アセットパスを保持するデータ構造体
/// </summary>
struct EnemyConfig {
    struct Paths {
        std::string modelDir = "resources/models/enemy";
        std::string modelFile = "taru.obj";
        std::string texture = "resources/models/enemy/taru.png";
    } paths;

    struct TransformConfig {
        F9Engine::Vector3 scale = { 0.5f, 0.5f, 0.5f };
        F9Engine::Vector3 rotate = { 90.0f, 0.0f, 0.0f };
    } transform;

    struct Movement {
        float moveSpeed = 6.0f;
        float gravity = -50.0f;
        float gravityScale = 1.0f;
        float turnCooldown = 0.5f;
        float heightOffset = 0.5f;
    } movement;

    struct Combat {
        int maxHP = 4;
        float hitInvincibilityDuration = 1.0f;
        float knockbackDuration = 0.6f;
        float knockbackSpeed = 7.0f;
        float knockbackJumpForce = 13.0f;
    } combat;

    struct HitFeedback {
        float meleeHitStop = 0.10f;
        float meleeShakeDuration = 0.09f;
        float meleeShakeIntensity = 3.0f;
        int meleeDamagePopup = 100;
        float rocketPunchHitStop = 0.10f;
        float rocketPunchShakeDuration = 0.10f;
        float rocketPunchShakeIntensity = 3.2f;
        int defaultBulletDamage = 1;
        int defaultBulletPopup = 25;
        float popupOffsetY = 1.2f;
        float bulletKnockbackDuration = 0.10f;
        float bulletKnockbackTilt = -20.0f;
        float deadlyKnockbackTilt = -35.0f;
        float deadlyFlashDuration = 0.48f;
        float hitFlashDuration = 0.24f;
        float flashInterval = 0.04f;
        float deathRollSpeed = 360.0f;
        float knockbackTiltReturnSpeed = 8.0f;
        float knockbackLandEndRatio = 0.70f;
        float stanDuration = 3.0f;
    } hitFeedback;

    struct ColliderConfig {
        float radius = 0.5f;
    } collider;
};
