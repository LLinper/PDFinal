#pragma once

namespace cocos2d {
class Scene;
}

namespace game {

// 选角页：4 个角色 + 一句机制说明；选定后调 CreateChapter(id, seed) 进地图。
cocos2d::Scene* CreateCharacterSelect();

}  // namespace game
