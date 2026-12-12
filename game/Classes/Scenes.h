#pragma once

namespace cocos2d {
class Scene;
}

namespace game {

cocos2d::Scene* CreateMainMenu(const char* notice = nullptr);
cocos2d::Scene* CreateLanLobby();
void VerifySceneRoutes(void* target, bool& completed);

}  // namespace game
