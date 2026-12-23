#include "MapScene.h"
#include "DemoArt.h"
#include "core/Content.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

namespace game {
namespace {
using namespace cocos2d;
using Key = EventKeyboard::KeyCode;
using Index = std::uint8_t;
using Clock = std::chrono::steady_clock;

// The D1 chapter has nine columns. Coordinates are presentation-only;
// layer and branch membership are read from the snapshot, not node IDs.
constexpr float kNodeWidth = 88.f;
constexpr float kNodeHeight = 108.f;
constexpr int kRouteLength = 9;
using Positions = std::array<Vec2, core::kMaxMapNodes>;

bool HasMap(const core::RunState& run) {
    return run.chapterId < core::kChapterCount &&
           run.nodeCount > 0 && run.nodeCount <= core::kMaxMapNodes &&
           run.nodeCount == core::kChapters[run.chapterId].nodeCount;
}

Positions Layout(const core::RunState& run) {
    Positions positions{};
    if (!HasMap(run)) return positions;
    for (Index i = 0; i < run.nodeCount; ++i) {
        const auto layer = run.nodes[i].layer;
        int siblings = 0, ordinal = 0;
        for (Index j = 0; j < run.nodeCount; ++j) {
            if (run.nodes[j].layer != layer) continue;
            if (j < i) ++ordinal;
            ++siblings;
        }
        positions[i] = {76.f + 101.f * layer,
                        siblings == 1 ? 302.f : 386.f - 168.f * ordinal};
    }
    return positions;
}

template<class Visit>
void EachNext(const core::RunState& run, Index i, Visit visit) {
    const auto& node = run.nodes[i];
    for (int j = 0; j < node.nextCount && j < 2; ++j) {
        const auto target = node.next[j];
        if (target < run.nodeCount && target != i) visit(target);
    }
}

// Filter input on the snapshot only. Adventure owns validation and progression.
std::vector<Index> Choices(const core::RunState& run) {
    std::vector<Index> result;
    if (!HasMap(run) || run.reward.pending ||
        run.outcome != core::RunOutcome::Ongoing) return result;
    auto add = [&](Index i) {
        if (i < run.nodeCount && !run.nodes[i].cleared &&
            std::find(result.begin(), result.end(), i) == result.end()) result.push_back(i);
    };
    if (run.currentNode == core::kNoNode) {
        const auto& chapter = core::kChapters[run.chapterId];
        for (Index i = 0; i < chapter.entryCount && i < core::kMaxChapterEntries; ++i)
            add(chapter.entries[i]);
    } else if (run.currentNode < run.nodeCount && run.nodes[run.currentNode].cleared) {
        EachNext(run, run.currentNode, add);
    }
    return result;
}

const char* Badge(const core::MapNode& node) {
    switch (static_cast<core::NodeKind>(node.kind)) {
    case core::NodeKind::Treasure: return node.cleared ? "art/NODE-opened.png" : "art/NODE-treasure.png";
    case core::NodeKind::Rest: return "art/NODE-camp.png";
    case core::NodeKind::Boss: return "art/NODE-boss.png";
    default: break;
    }
    if (!node.encounter.enemyCount) return nullptr;
    switch (node.encounter.enemyIds[0]) {
    case 0: return "art/NODE-bandit.png";
    case 1: return "art/NODE-iron.png";
    case 3: case 4: return "art/NODE-mage.png";
    case 5: return "art/NODE-beetle.png";
    case 6: return "art/NODE-elite.png";
    default: return nullptr;
    }
}

std::string Detail(const core::MapNode& node) {
    const auto kind = static_cast<core::NodeKind>(node.kind);
    if (kind == core::NodeKind::Treasure) return node.cleared ? "已开宝箱" : "遗物宝箱";
    if (kind == core::NodeKind::Rest) return "营火";
    if (kind == core::NodeKind::Boss) return "首领";
    const auto& encounter = node.encounter;
    if (!encounter.enemyCount || encounter.enemyCount > core::kMaxEncounterEnemies ||
        encounter.enemyIds[0] >= core::kEnemyCount) return "";
    for (Index i = 1; i < encounter.enemyCount; ++i)
        if (encounter.enemyIds[i] != encounter.enemyIds[0]) return "混合敌群";
    return core::kEnemies[encounter.enemyIds[0]].name;
}

class AdventureMap final : public Scene {
    std::vector<Index> choices_;
    Index count_ = 0;
    Positions positions_{};
    size_t selected_ = 0;
    DrawNode* frame_ = nullptr;
    std::function<void(Index)> enter_;
    std::function<void()> quit_;
    Clock::time_point ready_{};
    const Rect confirm_{614,30,166,54};
    const Rect back_{798,30,132,54};

    void Text(const std::string& s, Vec2 at, float size, Color3B color) {
        auto* label = Label::createWithTTF(s, art::kDisplayFont, size);
        if (!label) return;
        label->setColor(color);
        label->setPosition(at);
        label->enableOutline({24,11,10,255},1);
        addChild(label);
    }

    void Focus() {
        if (choices_.empty()) return;
        const auto p = positions_[choices_[selected_]];
        frame_->clear();
        const Color4F light{1.f,0.78f,0.27f,1.f};
        frame_->drawCircle(p, 38, 0, 64, false, light);
        frame_->drawCircle(p, 40, 0, 64, false, light);
        frame_->drawTriangle(p+Vec2(-8,56),p+Vec2(8,56),p+Vec2(0,44),light);
    }

    void Dispatch(bool back) {
        const auto now = Clock::now();
        if (now < ready_ || (back ? !quit_ : (!enter_ || choices_.empty()))) return;
        ready_ = now + std::chrono::milliseconds(400);
        // Keep the callable alive even if it replaces this scene immediately.
        if (back) {
            auto callback = quit_;
            callback();
        } else {
            auto callback = enter_;
            callback(choices_[selected_]);
        }
    }

    void BindInput() {
        auto* keys = EventListenerKeyboard::create();
        keys->onKeyPressed = [this](Key k, Event*) {
            if (k == Key::KEY_ESCAPE || k == Key::KEY_G) return Dispatch(true);
            if (k == Key::KEY_ENTER || k == Key::KEY_F) return Dispatch(false);
            if (choices_.empty()) return;
            const bool prev = k == Key::KEY_W || k == Key::KEY_A;
            if (!prev && k != Key::KEY_S && k != Key::KEY_D) return;
            selected_ = (selected_ + (prev ? choices_.size() - 1 : 1)) % choices_.size();
            Focus();
        };
        auto* mouse = EventListenerMouse::create();
        mouse->onMouseDown = [this](EventMouse* e) {
            if (e->getMouseButton() != EventMouse::MouseButton::BUTTON_LEFT) return;
            const Vec2 p(e->getCursorX(), e->getCursorY());
            if (back_.containsPoint(p)) return Dispatch(true);
            if (confirm_.containsPoint(p)) return Dispatch(false);
            for (size_t n = 0; n < choices_.size(); ++n) {
                const auto c = positions_[choices_[n]];
                if (Rect(c.x - kNodeWidth / 2, c.y - kNodeHeight / 2, kNodeWidth, kNodeHeight).containsPoint(p)) {
                    selected_ = n;
                    return Focus();
                }
            }
        };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, this);
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    }

public:
    CREATE_FUNC(AdventureMap);

    void Build(const core::RunState& run, Index focus,
               const std::function<void(Index)>& enter, const std::function<void()>& quit) {
        setName("冒险地图");
        count_ = HasMap(run) ? run.nodeCount : 0;
        positions_ = Layout(run);
        choices_ = Choices(run);
        enter_ = enter;
        quit_ = quit;
        const Color3B muted{219,204,177}, jade{138,221,192};
        art::Backdrop(*this, art::kMap);
        art::Panel(*this, {480,300}, {960,600}, {18,13,10,56});
        art::Panel(*this,{480,505},{904,2},{174,124,59,255});
        art::Panel(*this, {480,544}, {916,76});
        Text("山 道", {131,544}, 32, art::kFocus);
        // D1: every route visits nine nodes, including treasure and rest.
        int cleared = 0;
        for (Index i = 0; i < count_; ++i) {
            if (run.nodes[i].cleared) ++cleared;
        }
        Text("进度  " + std::to_string(cleared) + "/" + std::to_string(kRouteLength), {325,544}, 21, jade);
        Text("生命  " + std::to_string(run.hp) + " / " + std::to_string(run.maxHp) +
             "       牌组  " + std::to_string(run.deckCount) +
             "       遗物  " + std::to_string(run.relicCount), {660,544}, 21, art::kText);

        auto* roads = DrawNode::create();
        addChild(roads);
        for (Index i = 0; i < count_; ++i) {
            EachNext(run, i, [&](Index j) {
                const bool active = i == run.currentNode &&
                    std::find(choices_.begin(), choices_.end(), j) != choices_.end();
                const bool travelled = run.nodes[i].cleared && run.nodes[j].cleared;
                const auto delta = positions_[j] - positions_[i];
                const auto length = delta.length();
                if (length < 72) return;
                const auto color = active ? Color4F(Color4B(255,202,95,255)) : travelled ?
                    Color4F(Color4B(138,221,192,255)) : Color4F(0.79f,0.61f,0.41f,0.8f);
                const auto direction = delta / length;
                for (float d=37; d<length-34; d+=9)
                    roads->drawDot(positions_[i]+direction*d, active ? 2.6f : 1.8f, color);
            });
        }
        for (Index i = 0; i < count_; ++i) {
            const auto& node = run.nodes[i];
            const auto p = positions_[i];
            const auto it = std::find(choices_.begin(), choices_.end(), i);
            const bool open = it != choices_.end();
            if (open && i == focus) selected_ = static_cast<size_t>(it - choices_.begin());
            const bool here = i == run.currentNode;
            const auto color = here || node.cleared ? jade : open ? art::kFocus : muted;
            const auto* image = Badge(node);
            auto* badge = image ? art::Place(*this,image,p,{70,70}) : nullptr;
            if (badge && !here && !open && !node.cleared) badge->setColor({216,201,190});
            if (badge && open) {
                badge->runAction(RepeatForever::create(Sequence::create(
                    ScaleBy::create(0.85f,1.045f), ScaleBy::create(0.85f,1.f/1.045f), nullptr)));
            }
            if (node.encounter.enemyCount > 1) {
                art::Panel(*this,p+Vec2(26,-20),{30,19},{108,42,24,255});
                Text("x"+std::to_string(node.encounter.enemyCount),p+Vec2(26,-20),15,art::kFocus);
            }
            art::Panel(*this,p-Vec2(0,49),{94,22},{26,13,14,211});
            Text(Detail(node),p-Vec2(0,49),15,color);
            art::Panel(*this,p-Vec2(0,70),{56,19},{26,13,14,192});
            Text(here ? "当前" : node.cleared ? "已完成" : open ? "可进入" :
                 "S"+std::string(i < 10 ? "0" : "")+std::to_string(i),p-Vec2(0,70),13,color);
        }
        frame_ = DrawNode::create();
        addChild(frame_);
        Focus();
        art::Panel(*this,{480,96},{904,2},{174,124,59,255});
        art::Panel(*this, {480,57}, {916,76});
        const bool enabled = enter_ && !choices_.empty();
        const char* hint = run.outcome != core::RunOutcome::Ongoing ? "章节已结束" :
            run.reward.pending ? "请先处理奖励" : !enabled ? "暂无可进入的节点" :
            "W / A 上一处     S / D 下一处     或点击节点选择";
        Text(hint, {308,57}, 18, art::kText);
        art::Panel(*this, {697,57}, confirm_.size, enabled ?
                   Color4B(107,68,25,255) : Color4B(49,44,40,255));
        Text("进入  F / Enter", {697,57}, 18, enabled ? art::kFocus : muted);
        art::Panel(*this, {864,57}, back_.size, {71,40,30,240});
        Text("退出  G / Esc", {864,57}, 18, art::kText);
        BindInput();
    }
};
}  // namespace

cocos2d::Scene* CreateMapScene(const core::RunState& run, std::uint8_t focus,
                               const std::function<void(std::uint8_t)>& onEnterNode,
                               const std::function<void()>& onQuit) {
    auto* scene = AdventureMap::create();
    if (scene) scene->Build(run, focus, onEnterNode, onQuit);
    return scene;
}
}  // namespace game
