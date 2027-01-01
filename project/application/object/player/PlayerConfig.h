#pragma once
#include "Vector3.h"
#include <string>

/// <summary>
/// プレイヤーの設定パラメータ・アセットパスを保持するデータ構造体
/// </summary>
struct PlayerConfig {
  struct Paths {
    std::string modelDir = "resources/models/player/";
    std::string modelFile = "player.obj";
    std::string texture = "resources/models/player/player.png";
    std::string hitSE = "resources/audio/SE/Hit.mp3";
    std::string damageSE = "resources/audio/SE/Damage.mp3";
    std::string pickupSE = "resources/audio/SE/Hit.mp3";
  } paths;

  struct Movement {
    float walkSpeed = 7.5f;               // 通常歩き速度 (m/s)
    float dashSpeed = 15.0f;              // ダッシュ走り速度 (m/s)
    float gravity = -50.0f;               // 重力加速度 (m/s^2)
    float jumpAcceleration = 17.0f;       // ジャンプ初速度 (従来24.0の半分の高さ)
    float airJumpVelocityMultiplier = 0.92f; // 2段ジャンプ初速倍率
    float coyoteDuration = 0.12f;         // 崖落ち後ジャンプ猶予時間 (秒)
    float jumpBufferDuration = 0.15f;     // 着地前ジャンプ先行入力猶予時間 (秒)
    float maxSlopeCos = 0.65f;            // 登れる最大傾斜（cos約49度）
    float maxStepHeight = 0.35f;          // 乗り越えられる段差の最大高さ (m)
    float groundSnapDistance = 0.35f;     // 地面吸着距離 (m)
    float landingStaggerDuration = 0.12f; // 着地時の怯み（硬直）時間 (秒)
    float landingStaggerMinFallSpeed =
        8.0f; // 着地怯みが発生する最小落下速度 (m/s)
    float landingSpeedMultiplier =
        0.25f; // 着地怯み中の移動速度倍率 (0.25 = 75%減速)
  } movement;

  struct Combat {
    int maxHitPoints = 6;                  // プレイヤー最大HP
    float hitInvincibilityDuration = 1.5f; // 被弾後の無敵時間 (秒)
    float meleeHitInvincibilityDuration = 0.30f; // 近接攻撃ヒット時の無敵余韻 (秒)
    float knockbackDuration = 0.25f;       // ノックバック持続時間 (秒)
    float knockbackSpeed = 7.0f;           // ノックバック初速 (m/s)
    float knockbackJumpForce = 6.0f;       // ノックバック時の跳ね上げ初速 (m/s)
    float nearEnemyDodgeSlowRadius = 4.5f; // 近接回避スロー検知半径 (m)
    float dodgeSlowDuration = 0.65f;       // 近接回避スロー持続時間 (秒)
    float dodgeSlowTimeScale = 0.32f;      // 近接回避スロー時のタイムスケール
    float dodgeSlowFadeIn = 0.30f;         // 近接回避スローフェードイン時間 (秒)
    float dodgeSlowFadeOut = 0.55f;        // 近接回避スローフェードアウト時間 (秒)
  } combat;

  struct Juice {
    float jumpStretchIntensity = 0.25f;   // ジャンプ時縦伸び量 (1.25倍)
    float jumpStretchDuration = 0.22f;    // ジャンプ伸縮時間 (秒)
    float landSquashIntensityMax = 0.32f; // 着地時最大縦潰れ量 (0.68倍)
    float landSquashDuration = 0.25f;     // 着地伸縮時間 (秒)
    float landSquashMinFallSpeed = 1.2f;  // 着地スクワッシュ発生最小落下速度 (m/s)
    float landSquashSpeedDivisor = 12.0f; // 着地スクワッシュ強度計算の除数
    float landStaggerSpeedDivisor = 16.0f;// 着地怯み係数計算の除数
    float landShakeDuration = 0.08f;      // 着地カメラシェイク時間 (秒)
    float landShakeIntensity = 0.35f;     // 着地カメラシェイク基本強度
  } juice;

  struct ColliderConfig {
    float radius = 0.50f;       // コライダー基本半径（1m立方体に合わせ0.5m）
    float modelRadius = 0.50f;  // 壁判定用モデル半径（1m立方体の半幅0.5m）
    float heightOffset = 0.50f; // 足元オフセット（1m立方体の底面が接地）
    float wallRayHeight = 0.0f; // 壁検知レイ発射高さ
    float headOffsetY = 0.0f;   // 互換用
    float headRadius = 0.50f;   // 互換用
    float bodyOffsetY = 0.0f;   // 胴体スフィア高さ（立方体中心）
    float bodyRadius = 0.50f;   // 胴体スフィア半径（0.5m）
    float attackOffsetY = 0.0f; // 攻撃AABB中心高さ（立方体中心と同じ高さ）
    float attackOffsetForward =
        0.95f; // 攻撃AABB前方オフセット（プレイヤー前方へ突き出す距離）
    float attackRadius = 0.50f; // 互換用
    F9Engine::Vector3 attackHalfSize = {
        0.55f, 0.55f,
        0.70f}; // 攻撃AABBの半径サイズ (横幅/2, 高さ/2, 前方リーチ長/2)
  } collider;

  struct Slide {
    float duration = 0.38f;           // スライディング持続時間 (秒)
    float initialSpeed = 22.0f;       // スライディング初速 (m/s)
    float invincibilityAfter = 0.15f; // 終了後無敵余韻 (秒)
  } slide;

  struct BackStep {
    float duration = 0.28f;           // バックステップ持続時間 (秒)
    float initialSpeed = 16.5f;       // バックステップ初速 (m/s)
    float jumpForce = 6.5f;           // 軽く後ろへ跳び退くY初速 (m/s)
    float invincibilityAfter = 0.15f; // 終了後無敵余韻 (秒)
  } backStep;

  struct Hover {
    float maxDuration = 2.0f;          // ホバー最大合計持続時間 (秒)
    float ascendSpeed = 4.5f;          // 緩やかな上昇速度 (m/s)
    float maxTotalHeight = 5.76f;      // ジャンプと合わせた最大上昇高度 (m)
    float holdTriggerDuration = 0.15f; // ホバー発動に必要な長押し時間 (秒)
    float triggerMaxVelY = 3.0f;       // ホバー移行を許可する最大Y速度 (m/s)
  } hover;

  struct Guard {
    float maxDuration = 3.0f;         // ガード最大継続時間 (秒)
    float bashDuration = 0.28f;       // バッシュ突進時間 (秒)
    float bashSpeed = 24.0f;          // バッシュ突進速度 (m/s)
    float invincibilityAfter = 0.20f; // ガード解除後無敵余韻 (秒)
  } guard;

  struct AttackAction {
    float duration = 0.36f;         // 攻撃全体の持続時間 (秒)
    float windupDuration = 0.04f;   // 近接攻撃の構え（予備動作）時間 (秒)
    float rushDuration = 0.22f;     // 打撃AABBヒットボックス持続時間 (秒)
    float recoveryDuration = 0.10f; // 打撃後のフォロースルー硬直時間 (秒)
    float rushSpeedMultiplier =
        0.0f; // 攻撃時の前進移動倍率（0.0 =
              // 体当たりせずその場でヒットボックス発生）
    float invincibilityAfter = 0.20f; // 攻撃終了後無敵余韻 (秒)
    float fistStrikeReachZ = 1.05f;   // 打撃時のこぶし前方突き出し距離 (m)
    F9Engine::Vector3 fistStrikeScale = {
        2.2f, 2.2f, 2.5f}; // 打撃時のみのこぶし巨大化スケール
    float attackLeanPitch = 0.42f; // 打撃時の本体前傾角度 (rad)
    float attackTwistYaw = 0.55f;  // 打撃時に左肩を前へ突き出すひねり角度 (rad)
    float attackBodyForwardOffset = 0.18f; // 打撃時の本体前方乗り出し距離 (m)
  } attackAction;

  struct DashAttack {
    float windupDuration = 0.03f;     // ダッシュ攻撃の予備動作時間 (秒)
    float rushDuration = 0.24f;       // 突進打撃AABBヒットボックス持続時間 (秒)
    float recoveryDuration = 0.10f;   // フォロースルー硬直時間 (秒)
    float rushSpeed = 24.0f;          // ダッシュ攻撃時の突進速度 (m/s)
    float invincibilityAfter = 0.20f; // 終了後無敵余韻 (秒)
  } dashAttack;

  struct RapidFire {
    float fireInterval = 0.09f;     // 連射間隔 (秒: 0.09 ≒ 秒間11発)
    float bulletSpeed = 0.72f;      // 実弾機関砲の高初速
    float bulletSpreadY = 0.025f;   // 連射時の上下ブレ幅
    float maxHeat = 1.0f;           // オーバーヒート最大熱量
    float heatPerShot = 0.08f;      // 1発あたりの発熱量
    float heatCoolRate = 0.35f;     // 通常時の冷却速度 (/秒)
    float overheatCoolRate = 0.45f; // オーバーヒート時のクールダウン速度 (/秒)
    float shootSlowdownDuration = 0.14f; // 射撃姿勢持続時間 (秒)
    float shootRecoilDuration = 0.08f;   // 射撃リコイル演出時間 (秒)
  } rapidFire;

  struct DropThrough {
    float duration = 0.30f;     // すり抜け足場床判定無視時間 (秒)
    float downVelocity = -6.0f; // すり抜け降下初速 (m/s)
  } dropThrough;

  struct WallJump {
    float wallCheckMargin = 0.14f;     // 壁接触とみなすモデル半径からの余裕距離 (m)
    float wallSlideMaxFallSpeed = 3.5f; // 壁ずり落ち時の最大落下速度 (m/s)
    float kickUpSpeed = 16.5f;         // 壁けり上方向初速 (m/s)
    float kickHorizontalSpeed = 13.0f; // 壁けり水平推進速度 (m/s)
    float controlLockDuration = 0.18f; // 壁けり直後の入力ロック時間 (秒)
  } wallJump;

  struct LockOn {
    float maxRange = 30.0f;            // ロックオン索敵最大距離 (m)
    float cameraNdcMargin = 0.95f;     // カメラ内判定のNDCマージン (1.0=画面端)
    float rushSpeed = 30.0f;           // ロックオン急接近突進速度 (m/s)
    float rushMaxDuration = 0.45f;     // ロックオン急接近の最大継続時間 (秒)
    float rushMaxRange = 8.5f;         // ロックオン近接が接近・チェインできる最大距離 (m)
    float triggerDistance = 1.35f;     // 急接近から近接打撃へ移行する距離 (m)
    float cursorBaseSize = 42.0f;      // ロックオンカーソル基本サイズ (px)
  } lockOn;

  struct InputConfig {
    float stickDeadzone = 0.20f;             // 左スティック移動デッドゾーン閾値
    float dropThroughStickThreshold = -0.50f;// すり抜け足場降下の下スティック閾値
  } input;
};

bool LoadPlayerConfig(PlayerConfig &config,
                      const std::string &filePath = "resources/config/player.json");
bool SavePlayerConfig(const PlayerConfig &config,
                      const std::string &filePath = "resources/config/player.json");
float GetPlayerInputStickDeadzone();
