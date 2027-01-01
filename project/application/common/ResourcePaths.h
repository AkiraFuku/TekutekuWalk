#pragma once
#include <string_view>

namespace ResourcePaths {

// ── Config JSON ──
inline constexpr const char* kConfigBoss               = "resources/config/boss.json";
inline constexpr const char* kConfigCamera             = "resources/config/camera.json";
inline constexpr const char* kConfigDamagePopup        = "resources/config/damage_popup.json";
inline constexpr const char* kConfigDisposableWeapon   = "resources/config/disposable_weapon.json";
inline constexpr const char* kConfigEnemy              = "resources/config/enemy.json";
inline constexpr const char* kConfigEnemyTypes         = "resources/config/enemy_types.json";
inline constexpr const char* kConfigGameObjects        = "resources/config/game_objects.json";
inline constexpr const char* kConfigGpuParticles       = "resources/config/gpu_particle_effects.json";
inline constexpr const char* kConfigPauseMenu          = "resources/config/pause_menu.json";
inline constexpr const char* kConfigPhases             = "resources/config/phases.json";
inline constexpr const char* kConfigPhysics            = "resources/config/physics.json";
inline constexpr const char* kConfigPlayer             = "resources/config/player.json";
inline constexpr const char* kConfigPlayerCustomize    = "resources/config/player_customize.json";
inline constexpr const char* kConfigPlayerSpecs        = "resources/config/player_customize_specs.json";
inline constexpr const char* kConfigPlayerHpUi         = "resources/config/player_hp_ui.json";
inline constexpr const char* kConfigPrefabs            = "resources/config/prefabs.json";
inline constexpr const char* kConfigScoreUi            = "resources/config/score_ui.json";
inline constexpr const char* kConfigStageGeneration    = "resources/config/stage_generation.json";
inline constexpr const char* kConfigStageList          = "resources/config/stage_list.json";
inline constexpr const char* kConfigTutorial           = "resources/config/tutorial.json";
inline constexpr const char* kConfigGameScene          = "resources/config/scenes/GameScene.json";
inline constexpr const char* kConfigStageSelectScene   = "resources/config/scenes/StageSelectScene.json";

// ── Stage Maps ──
inline constexpr const char* kStageMapsDir             = "resources/stages/maps";
inline constexpr const char* kStageMap1                = "resources/stages/maps/stage1.json";
inline constexpr const char* kStageMap2                = "resources/stages/maps/stage2.json";
inline constexpr const char* kStageMapTest             = "resources/stages/maps/test_stage.json";
inline constexpr const char* kStageMapDocAction        = "resources/stages/maps/doc_action_showcase.json";
inline constexpr const char* kStageMapDocBoss          = "resources/stages/maps/doc_boss_showcase.json";

// ── Audio ──
inline constexpr const char* kAudioBgmLoop             = "resources/audio/BGM/bgm_Loop.mp3";

// ── Textures ──
inline constexpr const char* kTexWhite                 = "resources/textures/common/white.png";
inline constexpr const char* kTexYellow                = "resources/textures/common/Yellow.png";
inline constexpr const char* kTexGrass                 = "resources/textures/common/grass.png";
inline constexpr const char* kTexGradationLine         = "resources/textures/effects/gradationLine.png";
inline constexpr const char* kTexEffect                = "resources/textures/effects/Efect.png";
inline constexpr const char* kTexCircleShadow          = "resources/textures/props/circle_shadow.png";
inline constexpr const char* kTexSkybox                = "resources/textures/skybox/output_skybox.dds";
inline constexpr const char* kTexStageSelectBg         = "resources/stages/maps/863603.png";
inline constexpr const char* kTexPlayer                = "resources/models/player/player.png";
inline constexpr const char* kTexGarage                = "resources/models/garage/garage.png";

// ── UI ──
inline constexpr const char* kUiStageSelectDir            = "resources/ui/stage_select/";
inline constexpr const char* kUiStageSelectCustomize      = "resources/ui/stage_select/Customize.png";
inline constexpr const char* kUiStageSelectTelopCustomize = "resources/ui/stage_select/telop_customize.png";
inline constexpr const char* kUiStageSelectBack           = "resources/ui/stage_select/Back.png";

// ── Models ──
inline constexpr const char* kModelDirPlayer           = "resources/models/player";
inline constexpr const char* kModelPlayer              = "player.obj";
inline constexpr const char* kModelPlayerCursor        = "playerCursor.obj";
inline constexpr const char* kModelDirGarage           = "resources/models/garage/";
inline constexpr const char* kModelGarage              = "garage.obj";

// ── Stage Helpers ──
inline bool IsBossStagePath(std::string_view path) {
    return path.find("ring_island.json") != std::string_view::npos ||
           path.find("stage2.json") != std::string_view::npos ||
           path.find("doc_boss_showcase.json") != std::string_view::npos;
}

} // namespace ResourcePaths
