#include "Scenes.h"

#include <initializer_list>
#include <iterator>
#include <vector>

#include <cocos2d.h>

#include "DemoArt.h"

namespace game {
namespace {

using namespace cocos2d;

constexpr auto kFont = "fonts/NotoSansSC-Regular.otf";
using art::kText;
using art::kFocus;

enum class Page { MainMenu, Lobby, CharacterSelect, Map, Battle, Result, Quit };
enum class Mode { Solo, Lan };

struct Route {
    const char* label;
    Page page;
    Mode mode;
};

Scene* CreatePage(Page page, Mode mode);

void Navigate(const Route& route) {
    auto* director = Director::getInstance();
    if (route.page == Page::Quit) {
        director->end();
    } else if (auto* next = CreatePage(route.page, route.mode)) {
        director->replaceScene(next);
    }
}

Scene* BuildPage(const char* title, std::initializer_list<Route> routes, Route back,
                 const char* background, bool showCharacters = false) {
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
    art::Backdrop(*scene, background);
    if (showCharacters) {
        art::Place(*scene, art::kWarrior, center + Vec2(-242, -2), {163, 240});
        art::Place(*scene, art::kMage, center + Vec2(242, -2), {163, 240});
    }
    const auto panelCenter = center + Vec2(0, 19);
    art::Panel(*scene, panelCenter, {346, 314}, Color4B(116, 81, 44, 180));
    art::Panel(*scene, panelCenter, {342, 310});
    art::Panel(*scene, center + Vec2(0, 95), {66, 2}, Color4B(201, 162, 39, 255));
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
    items.front()->setColor(kFocus);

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
            items[index]->setColor(kFocus);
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

Scene* CreatePage(Page page, Mode mode) {
    const Route home{"返回主菜单", Page::MainMenu, mode};
    const Route quit{"退出", Page::Quit, mode};
    switch (page) {
    case Page::MainMenu:
        return BuildPage("牌组冒险", {{"单机冒险", Page::CharacterSelect, Mode::Solo},
                         {"局域网", Page::Lobby, Mode::Lan}, quit}, quit, art::kMenu);
    case Page::Lobby:
        return CreateLanLobby();
    case Page::CharacterSelect: {
        const Route back = mode == Mode::Solo ? home : Route{"返回大厅", Page::Lobby, mode};
        const Route onward = mode == Mode::Solo ? Route{"进入地图", Page::Map, mode}
                                                : Route{"进入战斗", Page::Battle, mode};
        return BuildPage("选择角色", {onward, back}, back, art::kMenu, true);
    }
    case Page::Map:
        return BuildPage("冒险地图", {{"进入战斗", Page::Battle, mode}, home}, home, art::kMap);
    case Page::Battle: {
        const Route back = mode == Mode::Solo ? Route{"返回地图", Page::Map, mode}
                                              : Route{"返回大厅", Page::Lobby, mode};
        return BuildPage("战斗", {{"查看结算", Page::Result, mode}, back}, back, art::kArena);
    }
    case Page::Result:
        return BuildPage("结算", {home}, home, art::kResult);
    case Page::Quit:
        return nullptr;
    }
    return nullptr;
}

}  // namespace

cocos2d::Scene* CreateMainMenu(const char* notice) {
    auto* scene = CreatePage(Page::MainMenu, Mode::Solo);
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
    struct Visit {
        const char* title;
        Key next;
        bool selectSecond = false;
    };
    static constexpr Visit visits[] = {
        {"牌组冒险", Key::KEY_ENTER},
        {"选择角色", Key::KEY_F},
        {"冒险地图", Key::KEY_ENTER},
        {"战斗", Key::KEY_ENTER},
        {"结算", Key::KEY_ENTER},
        {"牌组冒险", Key::KEY_F, true},
        {"联机大厅", Key::KEY_G},
        {"牌组冒险", Key::KEY_ESCAPE},
    };
    auto* director = Director::getInstance();
    director->getScheduler()->schedule([director, &completed, index = std::size_t{0}](float) mutable {
        const auto* scene = director->getRunningScene();
        const auto& visit = visits[index];
        if (!scene || scene->getName() != visit.title) {
            director->end();
            return;
        }
        auto* dispatcher = director->getEventDispatcher();
        if (visit.selectSecond) {
            EventKeyboard down(Key::KEY_S, true);
            dispatcher->dispatchEvent(&down);
        }
        EventKeyboard confirm(visit.next, true);
        dispatcher->dispatchEvent(&confirm);
        completed = ++index == std::size(visits);
    }, target, 0.1f, static_cast<unsigned>(std::size(visits) - 1), 0.2f, false, "scene-smoke");
}

}  // namespace game
