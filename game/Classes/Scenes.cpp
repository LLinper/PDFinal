#include "DemoArt.h"
#include "Scenes.h"

#include <initializer_list>
#include <vector>

#include <cocos2d.h>

#include "BattleView.h"
#include "ChapterFlow.h"
#include "RewardPopup.h"
#include "LanStageHud.h"
#include "CharacterSelectScene.h"

namespace game {
namespace {

using namespace cocos2d;

constexpr auto kFont = art::kDisplayFont;
const Color3B kText(239, 242, 249);
const Color3B kFocused(255, 205, 107);

enum class Page { MainMenu, Lobby, CharacterSelect, Quit };

struct Route {
    const char* label;
    Page page;
};

Scene* CreatePage(Page page);

void Navigate(const Route& route) {
    auto* director = Director::getInstance();
    if (route.page == Page::Quit) {
        director->end();
    } else if (auto* next = CreatePage(route.page)) {
        director->replaceScene(next);
    }
}

Scene* BuildPage(const char* title, std::initializer_list<Route> routes, Route back) {
    auto* scene = Scene::create();
    scene->setName(title);
    auto* director = Director::getInstance();
    const auto size = director->getVisibleSize();
    const auto origin = director->getVisibleOrigin();
    const auto center = origin + Vec2(size.width / 2, size.height / 2);

    art::Hall(*scene);
    art::Title(*scene,"牌 组 冒 险");
    art::Hero(*scene,0,{156,222},{260,330});
    if (auto* mage = art::Hero(*scene,1,{804,222},{260,330})) mage->setFlippedX(true);

    auto* menu = Menu::create();
    menu->setPosition(center + Vec2(0, -54));
    scene->addChild(menu);
    std::vector<MenuItemLabel*> items;
    for (const auto& route : routes) {
        auto* label = Label::createWithTTF(route.label, kFont, 28);
        if (!label) {
            return nullptr;
        }
        auto* item = MenuItemLabel::create(label, [route](Ref*) { Navigate(route); });
        item->setContentSize({264,54});
        label->setAnchorPoint({0.5f,0.5f});
        label->setPosition(132,27);
        item->setColor(kText);
        menu->addChild(item);
        items.push_back(item);
    }
    menu->alignItemsVerticallyWithPadding(14);
    for (auto* item : items) {
        const auto at = item->getPosition() + menu->getPosition();
        art::Banner(*scene,at,264,54);
    }
    menu->setLocalZOrder(1);
    items.front()->setColor(kFocused);

    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [items,menu](EventMouse* e) {
        const Vec2 p = menu->convertToNodeSpace({e->getCursorX(),e->getCursorY()});
        for (auto* item : items) item->setScale(item->getBoundingBox().containsPoint(p) ? 1.08f : 1.f);
    };
    scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse,scene);
    auto* keyboard = EventListenerKeyboard::create();
    keyboard->onKeyPressed = [items, back, index = std::size_t{0}](EventKeyboard::KeyCode key,
                                                                   Event*) mutable {
        using Key = EventKeyboard::KeyCode;
        switch (key) {
        case Key::KEY_W:
        case Key::KEY_A:
        case Key::KEY_S:
        case Key::KEY_D: {
            const bool previous = key == Key::KEY_W || key == Key::KEY_A;
            items[index]->setColor(kText);
            const auto offset = previous ? items.size() - 1 : 1;
            index = (index + offset) % items.size();
            items[index]->setColor(kFocused);
            break;
        }
        case Key::KEY_ENTER:
        case Key::KEY_F:
            items[index]->activate();
            break;
        case Key::KEY_ESCAPE:
        case Key::KEY_G:
            Navigate(back);
            break;
        default:
            break;
        }
    };
    scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, scene);
    return scene;
}

Scene* CreatePage(Page page) {
    const Route quit{"退出", Page::Quit};
    switch (page) {
    case Page::MainMenu:
        return BuildPage("牌组冒险", {{"单机冒险", Page::CharacterSelect},
                         {"局域网", Page::Lobby}, quit}, quit);
    case Page::Lobby:
        return CreateLanLobby();
    case Page::CharacterSelect: {
        auto* select = CreateCharacterSelect();
        return select ? select : CreateMainMenu("选角界面暂不可用");
    }
    case Page::Quit:
        return nullptr;
    }
    return nullptr;
}

}  // namespace

cocos2d::Scene* CreateMainMenu(const char* notice) {
    auto* scene = CreatePage(Page::MainMenu);
    if (scene && notice) {
        auto* message = Label::createWithTTF(notice, kFont, 20);
        if (message) {
            message->setPosition(Vec2(480, 77));
            scene->addChild(message);
        }
    }
    return scene;
}

// K1 的宝箱在 S06。独立用真实按键检查弹窗，不要求首战后立即进入宝箱。
static bool VerifyTreasurePopup(Scene& scene) {
    auto* icons = Node::create();
    for (unsigned i=0; i<core::kRelicCount; ++i)
        if (!art::Icon(*icons,true,i,{0,0},48)) return false;
    for (unsigned i=0; i<core::kCardCount; ++i)
        if (!art::CardImage(*icons,core::kCards[i],{0,0},{48,48})) return false;
    for (unsigned i=0; i<4; ++i)
        if (!art::Hero(*icons,i,{0,0},{48,48})) return false;
    for (const char* path : {art::kEnemy,"art/EN-iron.png","art/EN-warlock.png","art/EN-horn.png",
                             "art/EN-jaw.png","art/EN-ridge.png","art/EN-elite.png","art/EN-boss.png"}) {
        auto* enemy = Sprite::create(path);
        if (!enemy || enemy->getContentSize().width != 512 || enemy->getContentSize().height != 768)
            return false;
    }
    core::RewardChoice reward;
    reward.kind = core::RewardKind::Relic;
    reward.pending = true;
    for (core::RelicId id = 0; id < core::kRelicCount && reward.count < core::kMaxRewardChoices; ++id) {
        if (core::kRelics[id].obtain == core::RelicObtain::Treasure)
            reward.relics[reward.count++] = id;
    }
    if (reward.count != 3) return false;
    int picked = -1;
    auto* popup = CreateRewardPopup(reward, [&picked](std::uint8_t i) { picked = i; });
    if (!popup) return false;
    scene.addChild(popup, 100);
    for (const auto key : {EventKeyboard::KeyCode::KEY_D, EventKeyboard::KeyCode::KEY_ENTER}) {
        EventKeyboard event(key, true);
        scene.getEventDispatcher()->dispatchEvent(&event);
    }
    popup->removeFromParent();
    return picked == 1;
}

void VerifySceneRoutes(void* target, bool& completed) {
    using Key = EventKeyboard::KeyCode;
    enum class Step { Menu, Select, Map, Battle, Returned, Escape,
                      Restored, Restarted, Lobby, Back, Done };
    enum class RouteTest { Win, Leave, Restart, Lose };
    auto* director = Director::getInstance();
    director->getScheduler()->schedule([director, &completed, step = Step::Lobby,
                                       test = RouteTest::Win, frame = director->getTotalFrames(),
                                       seed = std::uint32_t{}, before = std::uint32_t{},
                                       hero = std::uint8_t{}, cards = std::uint16_t{}](float) mutable {
        // 加载资源时调度器可能在同一帧补跑多次，等场景切换后再派发下一键。
        if (frame == director->getTotalFrames()) return;
        frame = director->getTotalFrames();
        auto* scene = director->getRunningScene();
        if (!scene || completed) return;
        const auto& name = scene->getName();
        const auto* map = name == "冒险地图" ?
            dynamic_cast<const ChapterMapInfo*>(scene->getUserObject()) : nullptr;
        const bool reward = map && scene->getChildByName("章节奖励");
        auto press = [director](Key key) {
            EventKeyboard event(key, true);
            director->getEventDispatcher()->dispatchEvent(&event);
        };

        switch (step) {
        case Step::Menu:
            if (name != "牌组冒险") break;
            press(Key::KEY_ENTER);
            step = Step::Select;
            return;
        case Step::Select:
            if (name != "选择角色") break;
            press(Key::KEY_ENTER);
            step = Step::Map;
            return;
        case Step::Map:
            if (!map || reward) break;
            seed = map->seed;
            hero = map->character;
            cards = map->deckCount;
            press(Key::KEY_ENTER);
            step = Step::Battle;
            return;
        case Step::Battle:
            if (name == "战斗") {
                if (test == RouteTest::Leave) {
                    // 在已有战利品的第二场先结束一回合，再主动退出。
                    press(Key::KEY_A);
                    press(Key::KEY_ENTER);
                    step = Step::Escape;
                } else if (!DriveChapterBattle(scene, test == RouteTest::Win)) {
                    break;
                }
                return;
            }
            if (name == "战败结算" && (test == RouteTest::Restart || test == RouteTest::Lose)) {
                press(test == RouteTest::Restart ? Key::KEY_ENTER : Key::KEY_R);
                step = test == RouteTest::Restart ? Step::Restarted : Step::Done;
                return;
            }
            if (test != RouteTest::Win || !reward) break;
            press(Key::KEY_ENTER);
            step = Step::Returned;
            return;
        case Step::Returned:
            if (!map || reward || map->deckCount != cards + 1) break;
            CCLOG("scene-smoke victory reward and map OK");
            // S00 的后继 S01、S03 都是战斗。选择默认分支并验证退出回滚。
            before = map->checksum;
            press(Key::KEY_ENTER);
            test = RouteTest::Leave;
            step = Step::Battle;
            return;
        case Step::Escape:
            if (name != "战斗") break;
            press(Key::KEY_ESCAPE);
            step = Step::Restored;
            return;
        case Step::Restored:
            if (!map || reward || map->checksum != before || map->seed != seed) break;
            CCLOG("scene-smoke restored chapter checksum=%u", before);
            press(Key::KEY_ENTER);
            test = RouteTest::Restart;
            step = Step::Battle;
            return;
        case Step::Restarted:
            if (!map || reward || map->seed == seed || map->character != hero ||
                map->deckCount != cards) break;
            CCLOG("scene-smoke restart hero=%u seed=%u -> %u", unsigned(hero), seed, map->seed);
            press(Key::KEY_ENTER);
            test = RouteTest::Lose;
            step = Step::Battle;
            return;
        case Step::Lobby:
            if (name != "牌组冒险" || !VerifyBattleControls() || !VerifyLanLoadout() ||
                !VerifyTreasurePopup(*scene) || !VerifyCampfireScene() || !VerifyLanStageHud()) break;
            CCLOG("scene-smoke initial relics, treasure popup and LAN HUD OK");
            press(Key::KEY_S);
            press(Key::KEY_ENTER);
            step = Step::Back;
            return;
        case Step::Back:
            if (name != "联机大厅") break;
            press(Key::KEY_G);
            step = Step::Menu;
            return;
        case Step::Done:
            if (name != "牌组冒险") break;
            CCLOG("scene-smoke defeat result and menu OK");
            completed = true;
            director->end();
            return;
        }
        CCLOG("scene-smoke step %d unexpected scene: %s", static_cast<int>(step), name.c_str());
        director->end();
    }, target, 0.05f, CC_REPEAT_FOREVER, 0.2f, false, "scene-smoke");
}

}  // namespace game
