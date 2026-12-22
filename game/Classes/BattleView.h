#pragma once

#include <functional>
#include <memory>

#include "BattleSession.h"

namespace cocos2d { class Scene; }

namespace game {

using BattleFinished = std::function<void(const core::BattleState&)>;
const char* LanErrorText(net::LanError error);
cocos2d::Scene* CreateBattleView(std::unique_ptr<net::BattleSession> session, bool confirmExit = false);
cocos2d::Scene* CreatePractice(std::uint8_t character);
// Takes ownership of the chapter's World; callbacks run on the Cocos thread.
cocos2d::Scene* CreateChapterBattle(core::World world, BattleFinished onFinish, std::function<void()> onLeave);

// 场景冒烟每次只派发一次键盘输入，等待动画结束后再继续。
bool DriveChapterBattle(cocos2d::Scene* scene, bool attack);
bool VerifyBattleControls();
bool VerifyLanLoadout();

}  // namespace game
