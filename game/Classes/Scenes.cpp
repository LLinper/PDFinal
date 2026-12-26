#include "DemoArt.h"
#include "Scenes.h"

#include <initializer_list>
#include <memory>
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

    // Concept 1: Full-bleed dark horror eclipse cover with live dynamic atmosphere.
    art::Panel(*scene, center, size, {8, 1, 3, 255});
    if (!art::Place(*scene, "art/SC-Throne.png", center, size, true)) return nullptr;

    // 1. Pulsing blood-eclipse crimson corona.
    if (auto* eclipseGlow = Sprite::create("art/UI-EclipseGlow.png")) {
        eclipseGlow->setPosition(origin + Vec2(422.f, 492.f));
        eclipseGlow->setBlendFunc(BlendFunc::ADDITIVE);
        eclipseGlow->setOpacity(120);
        scene->addChild(eclipseGlow, 1);
        eclipseGlow->runAction(RepeatForever::create(Sequence::create(
            Spawn::create(ScaleTo::create(2.2f, 1.12f), FadeTo::create(2.2f, 205), nullptr),
            Spawn::create(ScaleTo::create(2.2f, 0.96f), FadeTo::create(2.2f, 105), nullptr),
            nullptr)));
    }

    // 2. Creeping crimson-black bottom mist slowly drifting horizontally.
    if (auto* mist = Sprite::create("art/UI-CoverMist.png")) {
        mist->setPosition(origin + Vec2(size.width * 0.5f, 126.f));
        mist->setOpacity(205);
        scene->addChild(mist, 2);
        mist->runAction(RepeatForever::create(Sequence::create(
            Spawn::create(MoveBy::create(6.0f, {44.f, 0.f}), FadeTo::create(6.0f, 235), nullptr),
            Spawn::create(MoveBy::create(6.0f, {-44.f, 0.f}), FadeTo::create(6.0f, 180), nullptr),
            nullptr)));
    }

    // 3. Asymmetrical directional left shadow & breathing gothic horror vignette.
    if (auto* vignette = art::Place(*scene, "art/UI-CoverVignette.png", center, size, true)) {
        vignette->setLocalZOrder(3);
        vignette->setOpacity(228);
        vignette->runAction(RepeatForever::create(Sequence::create(
            FadeTo::create(2.8f, 248), FadeTo::create(2.8f, 210), nullptr)));
    }

    // 4. Rising glowing crimson embers & floating dark ash particles.
    for (int i = 0; i < 40; ++i) {
        auto* spark = DrawNode::create();
        const bool isAsh = (i % 3 == 0);
        const float r = isAsh ? (1.1f + 0.5f * (i % 3)) : (1.2f + 0.65f * (i % 3));
        const Color4F col = isAsh ? Color4F{0.72f, 0.60f, 0.56f, 0.48f}
                                  : Color4F{1.0f, 0.32f + 0.14f * (i % 3), 0.14f, 0.92f};
        spark->drawSolidCircle(Vec2::ZERO, r, 0, 8, col);
        const float x = origin.x + 14.f + static_cast<float>((i * 173) % 932);
        const float y = origin.y + 12.f + static_cast<float>((i * 89) % 440);
        spark->setPosition(x, y);
        spark->setOpacity(0);
        scene->addChild(spark, 4);
        const Vec2 drift(static_cast<float>((i % 19) - 9) * 2.2f, 130.f + static_cast<float>((i * 29) % 115));
        const float dur = 3.2f + 0.35f * static_cast<float>(i % 6);
        spark->runAction(RepeatForever::create(Sequence::create(
            DelayTime::create(0.14f * static_cast<float>(i % 15)),
            Spawn::create(MoveBy::create(dur, drift),
                          Sequence::create(FadeTo::create(dur * 0.3f, isAsh ? 130 : 230),
                                           FadeOut::create(dur * 0.7f), nullptr),
                          nullptr),
            MoveBy::create(0.f, -drift),
            nullptr)));
    }

    // 5. Shadowed floating cursed tarot silhouettes drifting behind the upper-left title.
    struct FloatSpec { Vec2 pos; float rot; float scale; float phase; };
    const FloatSpec kFloaters[] = {
        {{112.f, 476.f}, -14.f, 0.52f, 0.0f},
        {{338.f, 488.f},  19.f, 0.46f, 1.3f},
    };
    for (const auto& f : kFloaters) {
        if (auto* cardBg = Sprite::create("art/UI-FloatCard.png")) {
            cardBg->setPosition(origin + f.pos);
            cardBg->setRotation(f.rot);
            cardBg->setScale(f.scale);
            cardBg->setOpacity(135);
            scene->addChild(cardBg, 5);
            cardBg->runAction(Sequence::create(
                DelayTime::create(f.phase),
                RepeatForever::create(Sequence::create(
                    EaseSineInOut::create(Spawn::create(MoveBy::create(2.8f, {0.f, 7.f}),
                                                        RotateBy::create(2.8f, 1.8f), nullptr)),
                    EaseSineInOut::create(Spawn::create(MoveBy::create(2.8f, {0.f, -7.f}),
                                                        RotateBy::create(2.8f, -1.8f), nullptr)),
                    nullptr)),
                nullptr));
        }
    }

    // 6. Sharp blade-edged horror title (upper-left, asymmetrical).
    auto* heading = art::Place(*scene, "art/UI-Title.png", origin + Vec2(246.f, 466.f), {446.f, 152.f});
    if (!heading) return nullptr;
    heading->setLocalZOrder(6);
    const float titleBaseScale = heading->getScale();
    heading->runAction(RepeatForever::create(Sequence::create(
        EaseSineInOut::create(ScaleTo::create(2.6f, titleBaseScale * 1.016f)),
        EaseSineInOut::create(ScaleTo::create(2.6f, titleBaseScale)),
        nullptr)));

    // 7. Three tilted, staggered cursed tarot card menu buttons (lower-left fan).
    auto* menu = Menu::create();
    menu->setPosition(origin);
    scene->addChild(menu, 10);

    struct CardSpec {
        const char* texture;
        Vec2 pos;
        Size size;
        float restRot;
        int restZ;
    };
    const CardSpec kCardSpecs[] = {
        {"art/UI-CardSolo.png", {146.f, 184.f}, {152.f, 204.f},  -8.0f, 20},
        {"art/UI-CardLan.png",  {288.f, 162.f}, {134.f, 180.f},   4.0f, 15},
        {"art/UI-CardQuit.png", {408.f, 146.f}, {116.f, 156.f},  13.0f, 10},
    };

    struct CardEntry {
        MenuItem* item = nullptr;
        Sprite* face = nullptr;
        Sprite* glow = nullptr;
        Vec2 restPos;
        float restRot = 0.f;
        int restZ = 10;
    };

    std::vector<CardEntry> entries;
    std::size_t idx = 0;
    for (const auto& route : routes) {
        const auto& spec = kCardSpecs[idx < 3 ? idx : 2];
        auto* item = MenuItem::create([route](Ref*) { Navigate(route); });
        if (!item) return nullptr;
        item->setContentSize(spec.size);
        item->setAnchorPoint({0.5f, 0.5f});
        item->setPosition(spec.pos);
        item->setRotation(spec.restRot);
        const Vec2 cardCenter(spec.size.width * 0.5f, spec.size.height * 0.5f);

        auto* glow = art::Place(*item, "art/UI-CardGlow.png", cardCenter,
                                {spec.size.width * 1.24f, spec.size.height * 1.18f});
        if (!glow) return nullptr;
        glow->setLocalZOrder(-1);
        glow->setBlendFunc(BlendFunc::ADDITIVE);
        glow->setOpacity(0);

        auto* face = art::Place(*item, spec.texture, cardCenter, spec.size);
        if (!face) return nullptr;
        face->setLocalZOrder(0);

        menu->addChild(item, spec.restZ);
        entries.push_back({item, face, glow, spec.pos, spec.restRot, spec.restZ});
        ++idx;
    }

    // Share one focus between mouse hover and keyboard confirmation, with smooth card lift/straighten.
    auto focus = std::make_shared<std::size_t>(entries.size());
    auto select = [entries, focus](std::size_t next) {
        if (next >= entries.size() || *focus == next) return;
        *focus = next;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const auto& e = entries[i];
            const bool active = (i == next);
            e.item->stopAllActions();
            e.glow->stopAllActions();
            e.item->setLocalZOrder(active ? 30 : e.restZ);
            const Vec2 targetPos = active ? e.restPos + Vec2(0.f, 20.f) : e.restPos;
            const float targetRot = active ? 0.f : e.restRot;
            const float targetScale = active ? 1.08f : 1.0f;
            e.item->runAction(Spawn::create(
                EaseExponentialOut::create(MoveTo::create(0.24f, targetPos)),
                EaseExponentialOut::create(RotateTo::create(0.24f, targetRot)),
                EaseExponentialOut::create(ScaleTo::create(0.24f, targetScale)),
                nullptr));
            e.face->setColor(active ? Color3B(255, 255, 255) : Color3B(200, 190, 190));
            e.glow->runAction(FadeTo::create(0.22f, active ? 220 : 0));
        }
    };
    select(0);

    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [entries, focus, select](EventMouse* e) {
        const Vec2 cursor(e->getCursorX(), e->getCursorY());
        auto hit = [&](std::size_t i) {
            const Vec2 local = entries[i].item->convertToNodeSpace(cursor);
            const Size s = entries[i].item->getContentSize();
            return local.x >= 0.f && local.y >= 0.f && local.x <= s.width && local.y <= s.height;
        };
        if (*focus < entries.size() && hit(*focus)) return;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (hit(i)) {
                select(i);
                return;
            }
        }
    };
    scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, scene);
    auto* keyboard = EventListenerKeyboard::create();
    keyboard->onKeyPressed = [entries, back, focus, select](EventKeyboard::KeyCode key, Event*) {
        using Key = EventKeyboard::KeyCode;
        switch (key) {
        case Key::KEY_LEFT_ARROW:
        case Key::KEY_RIGHT_ARROW:
        case Key::KEY_W:
        case Key::KEY_A:
        case Key::KEY_S:
        case Key::KEY_D: {
            const bool previous = key == Key::KEY_W || key == Key::KEY_A || key == Key::KEY_LEFT_ARROW;
            select((*focus + (previous ? entries.size() - 1 : 1)) % entries.size());
            break;
        }
        case Key::KEY_ENTER:
        case Key::KEY_F:
            entries[*focus].item->activate();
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
            message->setPosition(Vec2(710, 56));
            message->setTextColor({255, 185, 165, 255});
            message->enableOutline({24, 4, 8, 255}, 2);
            scene->addChild(message, 40);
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
        case Step::Back: {
            if (name != "联机大厅") break;
            auto* ip = dynamic_cast<Label*>(scene->getChildByName("host-ip"));
            auto* port = dynamic_cast<Label*>(scene->getChildByName("host-port"));
            if (!ip || !port) break;
            press(Key::KEY_TAB);
            press(Key::KEY_1);
            press(Key::KEY_PERIOD);
            if (ip->getString() != "1.|") break;
            press(Key::KEY_ESCAPE);
            if (ip->getString() != "127.0.0.1") break;
            press(Key::KEY_TAB);
            press(Key::KEY_TAB);
            press(Key::KEY_0);
            press(Key::KEY_ENTER);
            if (port->getString() != "0|") break;
            press(Key::KEY_BACKSPACE);
            press(Key::KEY_8);
            press(Key::KEY_0);
            press(Key::KEY_ENTER);
            if (port->getString() != "80") break;
            press(Key::KEY_G);
            step = Step::Menu;
            return;
        }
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
