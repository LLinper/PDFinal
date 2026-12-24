#pragma once
#include <functional>
#include <memory>
#include "LanChapter.h"

namespace cocos2d { class Layer; class Scene; }
namespace net { class BattleSession; }

namespace game {

// Rebuild on a host update. The UI sends intent only, never edits either player's state.
cocos2d::Layer* CreateLanStageHud(const net::ChapterState& state, core::ActorId me,
    std::function<void(net::ChapterInput)> submit, std::function<void()> requestExit);
cocos2d::Scene* CreateLanStageScene(std::unique_ptr<net::BattleSession> session);
bool VerifyLanStageHud();

}  // namespace game
