#pragma once
#include "Camera.h"
#include "Object3d.h"
#include "Vector3.h"
#include "Vector4.h"
#include <memory>
#include <string>
#include <vector>

using namespace F9Engine;

/// <summary>
/// 右手メイン武器の種類
/// </summary>
enum class MainWeaponType {
    AssaultRifle = 0,
    HeavyMachineGun,
    Shotgun,
    PrecisionRifle,
    Count
};

/// <summary>
/// 足パーツの種類
/// </summary>
enum class LegPartType {
    StandardLeg = 0,
    LightweightLeg,
    HoverHeavyLeg,
    Count
};

/// <summary>
/// 右手メイン武器のスペック定義
/// </summary>
struct MainWeaponSpec {
    MainWeaponType type = MainWeaponType::AssaultRifle;
    std::string name;
    std::string description;
    std::string modelName = "PlayerMachineGunBox";
    std::string texturePath = "resources/textures/common/white.png";
    Vector4 color = { 0.25f, 0.28f, 0.32f, 1.0f };
    Vector3 scale = { 0.18f, 0.20f, 0.55f };
    Vector3 handOffsetIdle = { 0.0f, -0.05f, 0.16f };     // 非射撃時 (x:横, y:縦, z:前方)
    Vector3 handOffsetShooting = { 0.0f, 0.02f, 0.26f };  // 射撃時 (x:横, y:縦, z:前方)

    float fireInterval = 0.09f;     // 連射間隔 (秒)
    float bulletSpeed = 0.72f;      // 弾速
    int pelletCount = 1;            // 同時発射数 (1=単発, 複数=散弾)
    float spreadAngleRad = 0.025f;  // 拡散角 (ラジアン)
    float heatPerShot = 0.08f;      // 1発あたりの発熱量
    float heatCoolRate = 0.35f;     // 通常冷却速度 (/秒)
};

/// <summary>
/// 足パーツのスペック定義
/// </summary>
struct LegPartSpec {
    LegPartType type = LegPartType::StandardLeg;
    std::string name;
    std::string description;
    std::string modelName = "PlayerLegArmorBox";
    std::string texturePath = "resources/textures/common/white.png";
    bool useCustomModel = true; // false の場合はプレイヤー元の足をそのまま使用
    Vector4 color = { 0.28f, 0.32f, 0.38f, 1.0f };
    Vector3 scale = { 0.24f, 0.22f, 0.32f };
    Vector3 footOffset = { 0.0f, -0.02f, 0.02f }; // 足サブパーツからの覆いかぶせオフセット

    float walkSpeedMult = 1.0f;      // 歩き速度倍率
    float dashSpeedMult = 1.0f;      // ダッシュ速度倍率
    float jumpMult = 1.0f;           // ジャンプ力倍率
    int extraAirJumps = 0;           // 追加空中ジャンプ回数 (0=なし, 1=2段ジャンプ可)
    float hoverDurationMult = 1.0f;  // ホバー持続時間倍率
    float hoverAscendMult = 1.0f;    // ホバー上昇速度倍率
    float wallKickMult = 1.0f;       // 壁けり初速倍率
};

/// <summary>
/// プレイヤーの装備（右手武器・足パーツ）を全シーン間で共有・永続化する管理クラス
/// </summary>
class PlayerCustomizeManager {
public:
    static PlayerCustomizeManager* GetInstance();

    void Initialize();

    void SetMainWeapon(MainWeaponType type);
    void SetLegPart(LegPartType type);

    MainWeaponType GetMainWeaponType() const { return currentMainWeapon_; }
    LegPartType GetLegPartType() const { return currentLegPart_; }

    const MainWeaponSpec& GetCurrentMainWeapon() const;
    const LegPartSpec& GetCurrentLegPart() const;

    const std::vector<MainWeaponSpec>& GetAllMainWeapons() const { return weaponSpecs_; }
    const std::vector<LegPartSpec>& GetAllLegParts() const { return legSpecs_; }

    const MainWeaponSpec& GetMainWeaponSpec(MainWeaponType type) const;
    const LegPartSpec& GetLegPartSpec(LegPartType type) const;

    bool Save(const std::string& path = "resources/config/player_customize.json");
    bool Load(const std::string& path = "resources/config/player_customize.json");
    bool LoadSpecs(const std::string& path = "resources/config/player_customize_specs.json");

private:
    PlayerCustomizeManager();
    ~PlayerCustomizeManager() = default;
    PlayerCustomizeManager(const PlayerCustomizeManager&) = delete;
    PlayerCustomizeManager& operator=(const PlayerCustomizeManager&) = delete;

    void EnsureInitialized();

    bool isInitialized_ = false;
    MainWeaponType currentMainWeapon_ = MainWeaponType::AssaultRifle;
    LegPartType currentLegPart_ = LegPartType::StandardLeg;
    std::vector<MainWeaponSpec> weaponSpecs_;
    std::vector<LegPartSpec> legSpecs_;
};

/// <summary>
/// GameScene以外のシーン（StageSelect / GameOver / Clear / Customize等）で
/// プレイヤーObject3dへ現在のカスタマイズ装備見た目を追従・描画する共通ヘルパー
/// </summary>
class PlayerEquipmentVisual {
public:
    void Initialize(Camera* camera);
    void RefreshFromManager();
    void Update(Object3d* playerObj, Camera* camera);
    void Draw();

private:
    std::unique_ptr<Object3d> rightWeaponObj_;
    std::unique_ptr<Object3d> rightFootObj_;
    std::unique_ptr<Object3d> leftFootObj_;
    bool showCustomLegs_ = false;
};
