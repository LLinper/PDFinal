#pragma once

namespace cocos2d {
class Scene;
}

namespace game {

cocos2d::Scene* CreateMainMenu();
void VerifySceneRoutes(void* target, bool& completed);

}  // namespace game
