#pragma once
#include <functional>
#include "LanChapter.h"

namespace cocos2d { class Layer; }

namespace game {

// Rebuild on a host update. The UI sends intent only, never edits either player's state.
cocos2d::Layer* CreateLanStageHud(const net::ChapterState& state, core::ActorId me,
    std::function<void(net::ChapterInput)> submit, std::function<void()> requestExit);
bool VerifyLanStageHud();

}  // namespace game
