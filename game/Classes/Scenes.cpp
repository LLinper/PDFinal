#include "Scenes.h"

#include <initializer_list>
#include <vector>

#include <cocos2d.h>

#include "BattleView.h"
#include "CharacterSelectScene.h"

namespace game {
namespace {

using namespace cocos2d;

constexpr auto kFont = "fonts/NotoSansSC-Regular.otf";
const Color3B kText(239, 242, 249);
const Color3B kFocused(124, 223, 219);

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

    auto* heading = Label::createWithTTF(title, kFont, 46);
    if (!heading) {
        return nullptr;
    }
    auto* background = LayerGradient::create(Color4B(22, 44, 57, 255), Color4B(12, 18, 29, 255));
    background->setPosition(origin);
    background->setContentSize(size);
    scene->addChild(background);
    heading->setTextColor(Color4B(kText));
    heading->setPosition(center + Vec2(0, 143));
    scene->addChild(heading);

    auto* menu = Menu::create();
    menu->setPosition(center + Vec2(0, -25));
    scene->addChild(menu);
    std::vector<MenuItemLabel*> items;
    for (const auto& route : routes) {
        auto* label = Label::createWithTTF(route.label, kFont, 28);
        if (!label) {
            return nullptr;
        }
        auto* item = MenuItemLabel::create(label, [route](Ref*) { Navigate(route); });
        item->setColor(kText);
        menu->addChild(item);
        items.push_back(item);
    }
    menu->alignItemsVerticallyWithPadding(18);
    items.front()->setColor(kFocused);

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

void VerifySceneRoutes(void* target, bool& completed) {
    using Key = EventKeyboard::KeyCode;
    enum class Step { Menu, Select, Map, Battle, Returned, Lobby, Back, Done };
    enum class RouteTest { Leave, Lose, Win };
    auto* director = Director::getInstance();
    director->getScheduler()->schedule([director, &completed, step = Step::Lobby,
                                       test = RouteTest::Leave, frame = director->getTotalFrames()](float) mutable {
        // 加载资源时调度器可能在同一帧补跑多次，等场景切换后再派发下一键。
        if (frame == director->getTotalFrames()) return;
        frame = director->getTotalFrames();
        auto* scene = director->getRunningScene();
        if (!scene || completed) return;
        const auto& name = scene->getName();
        auto press = [director](Key key) {
            EventKeyboard event(key, true);
            director->getEventDispatcher()->dispatchEvent(&event);
        };

        switch (step) {
        case Step::Menu:
            if (name != "牌组冒险") break;
            if (test == RouteTest::Win) CCLOG("scene-smoke battle exit OK");
            press(Key::KEY_ENTER);
            step = Step::Select;
            return;
        case Step::Select:
            if (name != "选择角色") break;
            press(Key::KEY_ENTER);
            step = Step::Map;
            return;
        case Step::Map:
            if (name != "冒险地图" || scene->getChildByName("章节奖励")) break;
            press(Key::KEY_ENTER);
            step = Step::Battle;
            return;
        case Step::Battle:
            if (name == "战斗") {
                if (test == RouteTest::Leave) {
                    press(Key::KEY_ESCAPE);
                    test = RouteTest::Win;
                    step = Step::Menu;
                } else if (!DriveChapterBattle(scene, test == RouteTest::Win)) {
                    break;
                }
                return;
            }
            if (test == RouteTest::Lose && name == "战败结算") {
                press(Key::KEY_R);
                step = Step::Done;
                return;
            }
            if (test != RouteTest::Win || name != "冒险地图" || !scene->getChildByName("章节奖励")) break;
            press(Key::KEY_ENTER);
            step = Step::Returned;
            return;
        case Step::Returned:
            if (name != "冒险地图" || scene->getChildByName("章节奖励")) break;
            press(Key::KEY_ESCAPE);
            CCLOG("scene-smoke victory reward and map OK");
            test = RouteTest::Lose;
            step = Step::Menu;
            return;
        case Step::Lobby:
            if (name != "牌组冒险") break;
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
