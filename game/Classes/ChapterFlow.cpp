#include "ChapterFlow.h"

#include <memory>
#include <utility>

#include <cocos2d.h>

#include "BattleView.h"
#include "MapScene.h"
#include "ResultScene.h"
#include "RewardPopup.h"
#include "Scenes.h"
#include "core/Core.h"

namespace game {
namespace {

using cocos2d::Director;
using cocos2d::Scene;

void Show(Scene* scene) {
    Director::getInstance()->replaceScene(scene);
}

constexpr std::uint32_t NextSeed(std::uint32_t seed) {
    return seed == UINT32_MAX ? 1u : seed + 1u;
}
static_assert(NextSeed(0) == 1 && NextSeed(1) == 2 && NextSeed(UINT32_MAX) == 1);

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
        const auto before = adventure_.Save();
        if (adventure_.EnterNode(index).code != core::RunCode::Ok) return;
        if (adventure_.State().reward.pending || adventure_.State().nodes[index].cleared) {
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

cocos2d::Scene* CreateChapter(std::uint8_t characterId, std::uint32_t seed) {
    return std::make_shared<Chapter>(characterId, seed)->Start();
}

}  // namespace game
