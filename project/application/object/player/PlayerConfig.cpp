#include "PlayerConfig.h"
#include "JsonConfigHelper.h"

using namespace F9Engine;

namespace {
float sCachedStickDeadzone = 0.20f;
} // namespace

float GetPlayerInputStickDeadzone() { return sCachedStickDeadzone; }

bool LoadPlayerConfig(PlayerConfig &config, const std::string &filePath) {
  return JsonConfigHelper::LoadConfig(
      "PlayerConfig", filePath, "Player",
      [&config](const JsonManager::json &j) {
        JsonConfigHelper::ReadSection(j, "paths", [&](const JsonManager::json &jp) {
          JsonConfigHelper::ReadValue(jp, "modelDir", config.paths.modelDir);
          JsonConfigHelper::ReadValue(jp, "modelFile", config.paths.modelFile);
          JsonConfigHelper::ReadValue(jp, "texture", config.paths.texture);
          JsonConfigHelper::ReadValue(jp, "hitSE", config.paths.hitSE);
          JsonConfigHelper::ReadValue(jp, "damageSE", config.paths.damageSE);
          JsonConfigHelper::ReadValue(jp, "pickupSE", config.paths.pickupSE);
        });

        JsonConfigHelper::ReadSection(j, "movement", [&](const JsonManager::json &jm) {
          JsonConfigHelper::ReadValue(jm, "walkSpeed", config.movement.walkSpeed);
          JsonConfigHelper::ReadValue(jm, "dashSpeed", config.movement.dashSpeed);
          JsonConfigHelper::ReadValue(jm, "gravity", config.movement.gravity);
          JsonConfigHelper::ReadValue(jm, "jumpAcceleration", config.movement.jumpAcceleration);
          JsonConfigHelper::ReadValue(jm, "airJumpVelocityMultiplier", config.movement.airJumpVelocityMultiplier);
          JsonConfigHelper::ReadValue(jm, "coyoteDuration", config.movement.coyoteDuration);
          JsonConfigHelper::ReadValue(jm, "jumpBufferDuration", config.movement.jumpBufferDuration);
          JsonConfigHelper::ReadValue(jm, "maxSlopeCos", config.movement.maxSlopeCos);
          JsonConfigHelper::ReadValue(jm, "maxStepHeight", config.movement.maxStepHeight);
          JsonConfigHelper::ReadValue(jm, "groundSnapDistance", config.movement.groundSnapDistance);
          JsonConfigHelper::ReadValue(jm, "landingStaggerDuration", config.movement.landingStaggerDuration);
          JsonConfigHelper::ReadValue(jm, "landingStaggerMinFallSpeed", config.movement.landingStaggerMinFallSpeed);
          JsonConfigHelper::ReadValue(jm, "landingSpeedMultiplier", config.movement.landingSpeedMultiplier);
        });

        JsonConfigHelper::ReadSection(j, "combat", [&](const JsonManager::json &jc) {
          JsonConfigHelper::ReadValue(jc, "maxHitPoints", config.combat.maxHitPoints);
          JsonConfigHelper::ReadValue(jc, "hitInvincibilityDuration", config.combat.hitInvincibilityDuration);
          JsonConfigHelper::ReadValue(jc, "meleeHitInvincibilityDuration", config.combat.meleeHitInvincibilityDuration);
          JsonConfigHelper::ReadValue(jc, "knockbackDuration", config.combat.knockbackDuration);
          JsonConfigHelper::ReadValue(jc, "knockbackSpeed", config.combat.knockbackSpeed);
          JsonConfigHelper::ReadValue(jc, "knockbackJumpForce", config.combat.knockbackJumpForce);
          JsonConfigHelper::ReadValue(jc, "nearEnemyDodgeSlowRadius", config.combat.nearEnemyDodgeSlowRadius);
          JsonConfigHelper::ReadValue(jc, "dodgeSlowDuration", config.combat.dodgeSlowDuration);
          JsonConfigHelper::ReadValue(jc, "dodgeSlowTimeScale", config.combat.dodgeSlowTimeScale);
          JsonConfigHelper::ReadValue(jc, "dodgeSlowFadeIn", config.combat.dodgeSlowFadeIn);
          JsonConfigHelper::ReadValue(jc, "dodgeSlowFadeOut", config.combat.dodgeSlowFadeOut);
        });

        JsonConfigHelper::ReadSection(j, "juice", [&](const JsonManager::json &jj) {
          JsonConfigHelper::ReadValue(jj, "jumpStretchIntensity", config.juice.jumpStretchIntensity);
          JsonConfigHelper::ReadValue(jj, "jumpStretchDuration", config.juice.jumpStretchDuration);
          JsonConfigHelper::ReadValue(jj, "landSquashIntensityMax", config.juice.landSquashIntensityMax);
          JsonConfigHelper::ReadValue(jj, "landSquashDuration", config.juice.landSquashDuration);
          JsonConfigHelper::ReadValue(jj, "landSquashMinFallSpeed", config.juice.landSquashMinFallSpeed);
          JsonConfigHelper::ReadValue(jj, "landSquashSpeedDivisor", config.juice.landSquashSpeedDivisor);
          JsonConfigHelper::ReadValue(jj, "landStaggerSpeedDivisor", config.juice.landStaggerSpeedDivisor);
          JsonConfigHelper::ReadValue(jj, "landShakeDuration", config.juice.landShakeDuration);
          JsonConfigHelper::ReadValue(jj, "landShakeIntensity", config.juice.landShakeIntensity);
        });

        JsonConfigHelper::ReadSection(j, "collider", [&](const JsonManager::json &jc) {
          JsonConfigHelper::ReadValue(jc, "radius", config.collider.radius);
          JsonConfigHelper::ReadValue(jc, "modelRadius", config.collider.modelRadius);
          JsonConfigHelper::ReadValue(jc, "heightOffset", config.collider.heightOffset);
          JsonConfigHelper::ReadValue(jc, "wallRayHeight", config.collider.wallRayHeight);

          JsonConfigHelper::ReadSection(jc, "head", [&](const JsonManager::json &jh) {
            JsonConfigHelper::ReadValue(jh, "offsetY", config.collider.headOffsetY);
            JsonConfigHelper::ReadValue(jh, "radius", config.collider.headRadius);
          });
          JsonConfigHelper::ReadSection(jc, "body", [&](const JsonManager::json &jb) {
            JsonConfigHelper::ReadValue(jb, "offsetY", config.collider.bodyOffsetY);
            JsonConfigHelper::ReadValue(jb, "radius", config.collider.bodyRadius);
          });
          JsonConfigHelper::ReadSection(jc, "attack", [&](const JsonManager::json &ja) {
            JsonConfigHelper::ReadValue(ja, "offsetY", config.collider.attackOffsetY);
            JsonConfigHelper::ReadValue(ja, "offsetForward", config.collider.attackOffsetForward);
            JsonConfigHelper::ReadValue(ja, "radius", config.collider.attackRadius);
            if (ja.contains("halfSize") && ja["halfSize"].is_array() &&
                ja["halfSize"].size() >= 3) {
              config.collider.attackHalfSize = {ja["halfSize"][0].get<float>(),
                                                ja["halfSize"][1].get<float>(),
                                                ja["halfSize"][2].get<float>()};
            }
          });
        });

        JsonConfigHelper::ReadSection(j, "slide", [&](const JsonManager::json &js) {
          JsonConfigHelper::ReadValue(js, "duration", config.slide.duration);
          JsonConfigHelper::ReadValue(js, "initialSpeed", config.slide.initialSpeed);
          JsonConfigHelper::ReadValue(js, "invincibilityAfter", config.slide.invincibilityAfter);
        });

        JsonConfigHelper::ReadSection(j, "backStep", [&](const JsonManager::json &jb) {
          JsonConfigHelper::ReadValue(jb, "duration", config.backStep.duration);
          JsonConfigHelper::ReadValue(jb, "initialSpeed", config.backStep.initialSpeed);
          JsonConfigHelper::ReadValue(jb, "jumpForce", config.backStep.jumpForce);
          JsonConfigHelper::ReadValue(jb, "invincibilityAfter", config.backStep.invincibilityAfter);
        });

        JsonConfigHelper::ReadSection(j, "hover", [&](const JsonManager::json &jh) {
          JsonConfigHelper::ReadValue(jh, "maxDuration", config.hover.maxDuration);
          JsonConfigHelper::ReadValue(jh, "ascendSpeed", config.hover.ascendSpeed);
          JsonConfigHelper::ReadValue(jh, "maxTotalHeight", config.hover.maxTotalHeight);
          JsonConfigHelper::ReadValue(jh, "holdTriggerDuration", config.hover.holdTriggerDuration);
          JsonConfigHelper::ReadValue(jh, "triggerMaxVelY", config.hover.triggerMaxVelY);
        });

        JsonConfigHelper::ReadSection(j, "guard", [&](const JsonManager::json &jg) {
          JsonConfigHelper::ReadValue(jg, "maxDuration", config.guard.maxDuration);
          JsonConfigHelper::ReadValue(jg, "bashDuration", config.guard.bashDuration);
          JsonConfigHelper::ReadValue(jg, "bashSpeed", config.guard.bashSpeed);
          JsonConfigHelper::ReadValue(jg, "invincibilityAfter", config.guard.invincibilityAfter);
        });

        JsonConfigHelper::ReadSection(j, "attackAction", [&](const JsonManager::json &ja) {
          JsonConfigHelper::ReadValue(ja, "duration", config.attackAction.duration);
          JsonConfigHelper::ReadValue(ja, "windupDuration", config.attackAction.windupDuration);
          JsonConfigHelper::ReadValue(ja, "rushDuration", config.attackAction.rushDuration);
          JsonConfigHelper::ReadValue(ja, "recoveryDuration", config.attackAction.recoveryDuration);
          JsonConfigHelper::ReadValue(ja, "rushSpeedMultiplier", config.attackAction.rushSpeedMultiplier);
          JsonConfigHelper::ReadValue(ja, "invincibilityAfter", config.attackAction.invincibilityAfter);
          JsonConfigHelper::ReadValue(ja, "fistStrikeReachZ", config.attackAction.fistStrikeReachZ);
          if (ja.contains("fistStrikeScale") && ja["fistStrikeScale"].is_array() &&
              ja["fistStrikeScale"].size() >= 3) {
            config.attackAction.fistStrikeScale = {ja["fistStrikeScale"][0].get<float>(),
                                                   ja["fistStrikeScale"][1].get<float>(),
                                                   ja["fistStrikeScale"][2].get<float>()};
          }
          JsonConfigHelper::ReadValue(ja, "attackLeanPitch", config.attackAction.attackLeanPitch);
          JsonConfigHelper::ReadValue(ja, "attackTwistYaw", config.attackAction.attackTwistYaw);
          JsonConfigHelper::ReadValue(ja, "attackBodyForwardOffset", config.attackAction.attackBodyForwardOffset);
        });

        JsonConfigHelper::ReadSection(j, "dashAttack", [&](const JsonManager::json &jda) {
          JsonConfigHelper::ReadValue(jda, "windupDuration", config.dashAttack.windupDuration);
          JsonConfigHelper::ReadValue(jda, "rushDuration", config.dashAttack.rushDuration);
          JsonConfigHelper::ReadValue(jda, "recoveryDuration", config.dashAttack.recoveryDuration);
          JsonConfigHelper::ReadValue(jda, "rushSpeed", config.dashAttack.rushSpeed);
          JsonConfigHelper::ReadValue(jda, "invincibilityAfter", config.dashAttack.invincibilityAfter);
        });

        JsonConfigHelper::ReadSection(j, "rapidFire", [&](const JsonManager::json &jrf) {
          JsonConfigHelper::ReadValue(jrf, "fireInterval", config.rapidFire.fireInterval);
          JsonConfigHelper::ReadValue(jrf, "bulletSpeed", config.rapidFire.bulletSpeed);
          JsonConfigHelper::ReadValue(jrf, "bulletSpreadY", config.rapidFire.bulletSpreadY);
          JsonConfigHelper::ReadValue(jrf, "maxHeat", config.rapidFire.maxHeat);
          JsonConfigHelper::ReadValue(jrf, "heatPerShot", config.rapidFire.heatPerShot);
          JsonConfigHelper::ReadValue(jrf, "heatCoolRate", config.rapidFire.heatCoolRate);
          JsonConfigHelper::ReadValue(jrf, "overheatCoolRate", config.rapidFire.overheatCoolRate);
          JsonConfigHelper::ReadValue(jrf, "shootSlowdownDuration", config.rapidFire.shootSlowdownDuration);
          JsonConfigHelper::ReadValue(jrf, "shootRecoilDuration", config.rapidFire.shootRecoilDuration);
        });

        JsonConfigHelper::ReadSection(j, "dropThrough", [&](const JsonManager::json &jd) {
          JsonConfigHelper::ReadValue(jd, "duration", config.dropThrough.duration);
          JsonConfigHelper::ReadValue(jd, "downVelocity", config.dropThrough.downVelocity);
        });

        JsonConfigHelper::ReadSection(j, "wallJump", [&](const JsonManager::json &jw) {
          JsonConfigHelper::ReadValue(jw, "wallCheckMargin", config.wallJump.wallCheckMargin);
          JsonConfigHelper::ReadValue(jw, "wallSlideMaxFallSpeed", config.wallJump.wallSlideMaxFallSpeed);
          JsonConfigHelper::ReadValue(jw, "kickUpSpeed", config.wallJump.kickUpSpeed);
          JsonConfigHelper::ReadValue(jw, "kickHorizontalSpeed", config.wallJump.kickHorizontalSpeed);
          JsonConfigHelper::ReadValue(jw, "controlLockDuration", config.wallJump.controlLockDuration);
        });

        JsonConfigHelper::ReadSection(j, "lockOn", [&](const JsonManager::json &jl) {
          JsonConfigHelper::ReadValue(jl, "maxRange", config.lockOn.maxRange);
          JsonConfigHelper::ReadValue(jl, "cameraNdcMargin", config.lockOn.cameraNdcMargin);
          JsonConfigHelper::ReadValue(jl, "rushSpeed", config.lockOn.rushSpeed);
          JsonConfigHelper::ReadValue(jl, "rushMaxDuration", config.lockOn.rushMaxDuration);
          JsonConfigHelper::ReadValue(jl, "rushMaxRange", config.lockOn.rushMaxRange);
          JsonConfigHelper::ReadValue(jl, "triggerDistance", config.lockOn.triggerDistance);
          JsonConfigHelper::ReadValue(jl, "cursorBaseSize", config.lockOn.cursorBaseSize);
        });

        JsonConfigHelper::ReadSection(j, "input", [&](const JsonManager::json &ji) {
          JsonConfigHelper::ReadValue(ji, "stickDeadzone", config.input.stickDeadzone);
          JsonConfigHelper::ReadValue(ji, "dropThroughStickThreshold", config.input.dropThroughStickThreshold);
        });

        sCachedStickDeadzone = config.input.stickDeadzone;
      });
}

bool SavePlayerConfig(const PlayerConfig &config, const std::string &filePath) {
  return JsonConfigHelper::SaveConfig(
      filePath, "Player", [&config](JsonManager::json &j) {
        j["paths"] = {{"modelDir", config.paths.modelDir},
                      {"modelFile", config.paths.modelFile},
                      {"texture", config.paths.texture},
                      {"hitSE", config.paths.hitSE},
                      {"damageSE", config.paths.damageSE},
                      {"pickupSE", config.paths.pickupSE}};

        j["movement"] = {
            {"walkSpeed", config.movement.walkSpeed},
            {"dashSpeed", config.movement.dashSpeed},
            {"gravity", config.movement.gravity},
            {"jumpAcceleration", config.movement.jumpAcceleration},
            {"airJumpVelocityMultiplier", config.movement.airJumpVelocityMultiplier},
            {"coyoteDuration", config.movement.coyoteDuration},
            {"jumpBufferDuration", config.movement.jumpBufferDuration},
            {"maxSlopeCos", config.movement.maxSlopeCos},
            {"maxStepHeight", config.movement.maxStepHeight},
            {"groundSnapDistance", config.movement.groundSnapDistance},
            {"landingStaggerDuration", config.movement.landingStaggerDuration},
            {"landingStaggerMinFallSpeed", config.movement.landingStaggerMinFallSpeed},
            {"landingSpeedMultiplier", config.movement.landingSpeedMultiplier}};

        j["combat"] = {
            {"maxHitPoints", config.combat.maxHitPoints},
            {"hitInvincibilityDuration", config.combat.hitInvincibilityDuration},
            {"meleeHitInvincibilityDuration", config.combat.meleeHitInvincibilityDuration},
            {"knockbackDuration", config.combat.knockbackDuration},
            {"knockbackSpeed", config.combat.knockbackSpeed},
            {"knockbackJumpForce", config.combat.knockbackJumpForce},
            {"nearEnemyDodgeSlowRadius", config.combat.nearEnemyDodgeSlowRadius},
            {"dodgeSlowDuration", config.combat.dodgeSlowDuration},
            {"dodgeSlowTimeScale", config.combat.dodgeSlowTimeScale},
            {"dodgeSlowFadeIn", config.combat.dodgeSlowFadeIn},
            {"dodgeSlowFadeOut", config.combat.dodgeSlowFadeOut}};

        j["juice"] = {
            {"jumpStretchIntensity", config.juice.jumpStretchIntensity},
            {"jumpStretchDuration", config.juice.jumpStretchDuration},
            {"landSquashIntensityMax", config.juice.landSquashIntensityMax},
            {"landSquashDuration", config.juice.landSquashDuration},
            {"landSquashMinFallSpeed", config.juice.landSquashMinFallSpeed},
            {"landSquashSpeedDivisor", config.juice.landSquashSpeedDivisor},
            {"landStaggerSpeedDivisor", config.juice.landStaggerSpeedDivisor},
            {"landShakeDuration", config.juice.landShakeDuration},
            {"landShakeIntensity", config.juice.landShakeIntensity}};

        j["collider"] = {
            {"radius", config.collider.radius},
            {"modelRadius", config.collider.modelRadius},
            {"heightOffset", config.collider.heightOffset},
            {"wallRayHeight", config.collider.wallRayHeight},
            {"head",
             {{"offsetY", config.collider.headOffsetY},
              {"radius", config.collider.headRadius}}},
            {"body",
             {{"offsetY", config.collider.bodyOffsetY},
              {"radius", config.collider.bodyRadius}}},
            {"attack",
             {{"offsetY", config.collider.attackOffsetY},
              {"offsetForward", config.collider.attackOffsetForward},
              {"radius", config.collider.attackRadius},
              {"halfSize",
               {config.collider.attackHalfSize.x, config.collider.attackHalfSize.y,
                config.collider.attackHalfSize.z}}}}};

        j["slide"] = {{"duration", config.slide.duration},
                      {"initialSpeed", config.slide.initialSpeed},
                      {"invincibilityAfter", config.slide.invincibilityAfter}};

        j["backStep"] = {{"duration", config.backStep.duration},
                         {"initialSpeed", config.backStep.initialSpeed},
                         {"jumpForce", config.backStep.jumpForce},
                         {"invincibilityAfter", config.backStep.invincibilityAfter}};

        j["hover"] = {{"maxDuration", config.hover.maxDuration},
                      {"ascendSpeed", config.hover.ascendSpeed},
                      {"maxTotalHeight", config.hover.maxTotalHeight},
                      {"holdTriggerDuration", config.hover.holdTriggerDuration},
                      {"triggerMaxVelY", config.hover.triggerMaxVelY}};

        j["guard"] = {{"maxDuration", config.guard.maxDuration},
                      {"bashDuration", config.guard.bashDuration},
                      {"bashSpeed", config.guard.bashSpeed},
                      {"invincibilityAfter", config.guard.invincibilityAfter}};

        j["attackAction"] = {
            {"duration", config.attackAction.duration},
            {"windupDuration", config.attackAction.windupDuration},
            {"rushDuration", config.attackAction.rushDuration},
            {"recoveryDuration", config.attackAction.recoveryDuration},
            {"rushSpeedMultiplier", config.attackAction.rushSpeedMultiplier},
            {"invincibilityAfter", config.attackAction.invincibilityAfter},
            {"fistStrikeReachZ", config.attackAction.fistStrikeReachZ},
            {"fistStrikeScale",
             {config.attackAction.fistStrikeScale.x,
              config.attackAction.fistStrikeScale.y,
              config.attackAction.fistStrikeScale.z}},
            {"attackLeanPitch", config.attackAction.attackLeanPitch},
            {"attackTwistYaw", config.attackAction.attackTwistYaw},
            {"attackBodyForwardOffset", config.attackAction.attackBodyForwardOffset}};

        j["dashAttack"] = {
            {"windupDuration", config.dashAttack.windupDuration},
            {"rushDuration", config.dashAttack.rushDuration},
            {"recoveryDuration", config.dashAttack.recoveryDuration},
            {"rushSpeed", config.dashAttack.rushSpeed},
            {"invincibilityAfter", config.dashAttack.invincibilityAfter}};

        j["rapidFire"] = {{"fireInterval", config.rapidFire.fireInterval},
                          {"bulletSpeed", config.rapidFire.bulletSpeed},
                          {"bulletSpreadY", config.rapidFire.bulletSpreadY},
                          {"maxHeat", config.rapidFire.maxHeat},
                          {"heatPerShot", config.rapidFire.heatPerShot},
                          {"heatCoolRate", config.rapidFire.heatCoolRate},
                          {"overheatCoolRate", config.rapidFire.overheatCoolRate},
                          {"shootSlowdownDuration", config.rapidFire.shootSlowdownDuration},
                          {"shootRecoilDuration", config.rapidFire.shootRecoilDuration}};

        j["dropThrough"] = {{"duration", config.dropThrough.duration},
                            {"downVelocity", config.dropThrough.downVelocity}};

        j["wallJump"] = {{"wallCheckMargin", config.wallJump.wallCheckMargin},
                         {"wallSlideMaxFallSpeed", config.wallJump.wallSlideMaxFallSpeed},
                         {"kickUpSpeed", config.wallJump.kickUpSpeed},
                         {"kickHorizontalSpeed", config.wallJump.kickHorizontalSpeed},
                         {"controlLockDuration", config.wallJump.controlLockDuration}};

        j["lockOn"] = {{"maxRange", config.lockOn.maxRange},
                       {"cameraNdcMargin", config.lockOn.cameraNdcMargin},
                       {"rushSpeed", config.lockOn.rushSpeed},
                       {"rushMaxDuration", config.lockOn.rushMaxDuration},
                       {"rushMaxRange", config.lockOn.rushMaxRange},
                       {"triggerDistance", config.lockOn.triggerDistance},
                       {"cursorBaseSize", config.lockOn.cursorBaseSize}};

        j["input"] = {{"stickDeadzone", config.input.stickDeadzone},
                      {"dropThroughStickThreshold", config.input.dropThroughStickThreshold}};
      });
}
