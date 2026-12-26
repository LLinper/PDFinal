#include "ChapterFlow.h"

#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include <cocos2d.h>

#include "BattleView.h"
#include "DemoArt.h"
#include "MapScene.h"
#include "ResultScene.h"
#include "RewardPopup.h"
#include "Scenes.h"
#include "core/Core.h"

namespace game {
namespace {

using namespace cocos2d;

void Show(Scene* scene) {
    Director::getInstance()->replaceScene(scene);
}

constexpr std::uint32_t NextSeed(std::uint32_t seed) {
    return seed == UINT32_MAX ? 1u : seed + 1u;
}
static_assert(NextSeed(0) == 1 && NextSeed(1) == 2 && NextSeed(UINT32_MAX) == 1);

using CampClock = std::chrono::steady_clock;

Label* CampText(Node& parent, const std::string& text, float size, Vec2 at, Color3B color) {
    auto* label = Label::createWithTTF(text, art::kDisplayFont, size);
    if (!label) return nullptr;
    label->setPosition(at);
    label->setTextColor(Color4B(color));
    label->enableOutline({24,12,13,255}, 1);
    parent.addChild(label);
    return label;
}

// Single-player rest site. Adventure::EnterNode has already applied the
// one-time heal by the time this scene opens; this is purely presentation:
// a short fade, a living fire with rising embers, and the exact HP result.
class Campfire final : public Scene {
public:
    Campfire(int healed, int hp, int maxHp, std::function<void()> onContinue)
        : healed_(healed), hp_(hp), maxHp_(maxHp), onContinue_(std::move(onContinue)) {}

    bool init() override {
        if (!Scene::init()) return false;
        setName("营火休整");
        art::Backdrop(*this, art::kMap);
        art::Panel(*this, {480,300}, {960,600}, {19,10,12,176});

        auto* glow = DrawNode::create();
        glow->drawSolidCircle({480,361}, 153, 0, 64, {1.f,0.48f,0.15f,0.085f});
        glow->drawSolidCircle({480,361}, 108, 0, 64, {1.f,0.69f,0.26f,0.13f});
        addChild(glow, 1);
        glow->runAction(RepeatForever::create(Sequence::create(
            ScaleTo::create(0.28f,1.07f), ScaleTo::create(0.37f,0.94f),
            ScaleTo::create(0.18f,1.f), nullptr)));

        auto* fire = art::Place(*this, "art/PROP-fire.png", {480,360}, {300,380});
        if (!fire) return false;
        fire_ = fire;
        const float base = fire->getScale();
        fire->runAction(RepeatForever::create(Sequence::create(
            ScaleTo::create(0.16f,base*1.04f), ScaleTo::create(0.18f,base*0.985f),
            ScaleTo::create(0.14f,base), nullptr)));

        if (!CampText(*this, "营火休整", 38, {480,557}, Color3B(255,218,146))) return false;
        if (!CampText(*this, "火光暖了暖山路上的寒意", 18, {480,523}, Color3B(236,208,166))) return false;

        art::Panel(*this, {480,120}, {524,162}, {185,133,67,255});
        art::Panel(*this, {480,120}, {520,158}, {27,18,20,246});
        const Color3B mint(139,232,197);
        if (!CampText(*this, "生命回复 +" + std::to_string(healed_), 30, {480,160}, mint)) return false;
        if (!CampText(*this, "当前生命 " + std::to_string(hp_) + " / " + std::to_string(maxHp_),
                      20, {480,124}, Color3B(244,232,210))) return false;
        if (!CampText(*this, "F / Enter 或点击继续", 15, {480,90}, Color3B(255,219,151))) return false;

        auto* keys = EventListenerKeyboard::create();
        keys->onKeyPressed = [this](EventKeyboard::KeyCode key, Event*) {
            if (key == EventKeyboard::KeyCode::KEY_F || key == EventKeyboard::KeyCode::KEY_ENTER ||
                key == EventKeyboard::KeyCode::KEY_SPACE)
                Continue();
        };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, this);
        auto* mouse = EventListenerMouse::create();
        mouse->onMouseDown = [this](EventMouse* event) {
            if (event->getMouseButton() == EventMouse::MouseButton::BUTTON_LEFT) Continue();
        };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);

        opened_ = CampClock::now();
        schedule([this](float) { Ember(); }, 0.12f, "campfire-embers");
        return true;
    }

    bool HasFire() const { return fire_ != nullptr; }

    // Test hook: the debounce would otherwise drop an Enter dispatched without
    // a running frame clock. It only invokes the same continuation callback.
    void SmokeContinue() {
        closing_ = true;
        auto callback = std::move(onContinue_);
        if (callback) callback();
    }

private:
    void Continue() {
        if (closing_) return;
        if (CampClock::now() < opened_ + std::chrono::milliseconds(320)) return;
        closing_ = true;
        auto callback = std::move(onContinue_);
        if (callback) callback();
        else Director::getInstance()->replaceScene(CreateMainMenu());
    }

    void Ember() {
        if (closing_) return;
        const float phase = static_cast<float>(++embers_);
        const float x = 480.f + std::sin(phase * 1.73f) * (32.f + 20.f * std::sin(phase * 0.31f));
        const float y = 314.f + 16.f * std::sin(phase * 0.57f);
        const float half = 2.f + static_cast<float>(embers_ % 3);
        Vec2 v[] = {{x,y+half},{x+half*0.62f,y},{x,y-half},{x-half*0.62f,y}};
        auto* spark = DrawNode::create();
        spark->drawSolidPoly(v, 4, {1.f, 0.69f + 0.07f * static_cast<float>(embers_ % 3), 0.25f, 1.f});
        addChild(spark, 4);
        spark->runAction(Sequence::create(Spawn::create(
            MoveBy::create(1.05f, {std::sin(phase) * 28.f, 118.f + 44.f * std::fabs(std::sin(phase * 0.43f))}),
            FadeOut::create(1.05f), nullptr), RemoveSelf::create(), nullptr));
    }

    int healed_ = 0;
    int hp_ = 0;
    int maxHp_ = 0;
    std::function<void()> onContinue_;
    CampClock::time_point opened_{};
    Sprite* fire_ = nullptr;
    int embers_ = 0;
    bool closing_ = false;
};

Scene* MakeCampfireScene(int healed, int hp, int maxHp, std::function<void()> onContinue) {
    if (!onContinue) return nullptr;
    auto* scene = new Campfire(healed, hp, maxHp, std::move(onContinue));
    if (!scene->init()) {
        delete scene;
        return nullptr;
    }
    scene->autorelease();
    return scene;
}

class Chapter final : public std::enable_shared_from_this<Chapter> {
public:
    Chapter(std::uint8_t characterId, std::uint32_t seed)
        : adventure_(core::Adventure::Create(characterId, seed)), characterId_(characterId), seed_(seed) {}

    Scene* Start() {
        return adventure_.IsValid() ? Map() : CreateMainMenu("无法创建冒险");
    }

private:
    Scene* Map(const char* notice = nullptr) {
        const auto self = shared_from_this();
        const auto& state = adventure_.State();
        auto* scene = CreateMapScene(state, state.currentNode,
            [self](std::uint8_t index) { self->Enter(index); },
            [] { Show(CreateMainMenu()); });
        if (!scene) return CreateMainMenu("地图界面暂不可用");

        auto* info = new ChapterMapInfo();
        info->seed = seed_;
        info->checksum = adventure_.Save().checksum;
        info->character = characterId_;
        info->deckCount = state.deckCount;
        scene->setUserObject(info);
        info->release();

        if (notice) {
            auto* label = cocos2d::Label::createWithTTF(notice, "fonts/NotoSansSC-Regular.otf", 18);
            if (label) {
                label->setPosition({480,470});
                label->setColor({239,135,116});
                scene->addChild(label, 10);
            }
        }

        if (state.reward.pending) {
            auto* popup = CreateRewardPopup(state.reward,
                [self](std::uint8_t index) {
                    if (self->adventure_.ChooseReward(index).code != core::RunCode::Ok) {
                        Show(CreateMainMenu("领取奖励失败"));
                        return;
                    }
                    Show(self->Map());
                },
                [self] {
                    if (self->adventure_.SkipReward().code != core::RunCode::Ok) {
                        Show(CreateMainMenu("跳过奖励失败"));
                        return;
                    }
                    Show(self->Map());
                });
            if (!popup) return CreateMainMenu("无法显示奖励");
            scene->addChild(popup, 100);
        }
        return scene;
    }

    void RestoreMap(const core::RunSnapshot& before, const char* notice = nullptr) {
        if (!adventure_.Load(before)) {
            Show(CreateMainMenu("无法恢复战前进度"));
            return;
        }
        Show(Map(notice));
    }

    void Enter(std::uint8_t index) {
        // EnterNode 会先移动 currentNode，退出时必须回到选择节点之前。
        const int hpBefore = adventure_.State().hp;
        const auto before = adventure_.Save();
        if (adventure_.EnterNode(index).code != core::RunCode::Ok) return;
        const auto& entered = adventure_.State();
        // Rest resolves inside EnterNode. Show its one-time heal as a proper
        // transition instead of dropping straight back to the map.
        if (entered.nodes[index].kind == static_cast<std::uint8_t>(core::NodeKind::Rest)) {
            const auto self = shared_from_this();
            auto* camp = MakeCampfireScene(entered.hp - hpBefore, entered.hp, entered.maxHp,
                [self] { Show(self->Map()); });
            if (camp) {
                auto* fade = TransitionFade::create(0.28f, camp);
                Show(fade ? fade : camp);
                return;
            }
            Show(Map());
            return;
        }
        if (entered.reward.pending || entered.nodes[index].cleared) {
            Show(Map());
            return;
        }
        auto world = core::World::Create(adventure_.MakeBattleConfig(), adventure_.State().rngState);
        if (!world.IsValid()) {
            RestoreMap(before, "无法创建章节战斗，已恢复节点选择");
            return;
        }
        const auto self = shared_from_this();
        auto* battle = CreateChapterBattle(std::move(world),
            [self](const core::BattleState& final) { self->CompleteBattle(final); },
            [self, before] { self->RestoreMap(before); });
        if (!battle) {
            RestoreMap(before, "战斗界面暂不可用，已恢复节点选择");
            return;
        }
        Show(battle);
    }

    void CompleteBattle(const core::BattleState& final) {
        if (adventure_.ApplyBattleResult(final).code != core::RunCode::Ok) {
            Show(CreateMainMenu("无法回写战斗结果"));
            return;
        }
        const auto& state = adventure_.State();
        if (state.outcome == core::RunOutcome::Ongoing) {
            Show(Map());
            return;
        }
        const auto self = shared_from_this();
        auto* result = CreateResultScene(state,
            [self] { Show(CreateChapter(self->characterId_, NextSeed(self->seed_))); },
            [] { Show(CreateMainMenu()); });
        if (result) result->setName(state.outcome == core::RunOutcome::Defeat ? "战败结算" : "胜利结算");
        Show(result ? result : CreateMainMenu("结算界面暂不可用"));
    }

    core::Adventure adventure_;
    const std::uint8_t characterId_;
    const std::uint32_t seed_;
};

}  // namespace

bool VerifyCampfireScene() {
    bool continued = false;
    Scene* scene = MakeCampfireScene(10, 60, 70, [&continued] { continued = true; });
    auto* campfire = dynamic_cast<Campfire*>(scene);
    if (!campfire || campfire->getName() != "营火休整" || !campfire->HasFire()) return false;
    campfire->SmokeContinue();
    return continued;
}

cocos2d::Scene* CreateChapter(std::uint8_t characterId, std::uint32_t seed) {
    return std::make_shared<Chapter>(characterId, seed)->Start();
}

}  // namespace game
