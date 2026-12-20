#include "MapScene.h"
#include "DemoArt.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

namespace game {
namespace {
using namespace cocos2d;
using Key = EventKeyboard::KeyCode;
using Index = std::uint8_t;
using Clock = std::chrono::steady_clock;

// Only the presentation of this chapter is fixed. Edges come from RunState.
Vec2 Position(Index i, Index count) {
    static const Vec2 slots[] = {{96,388},{96,220},{248,304},{402,388},
                                 {402,220},{554,304},{710,304},{864,304}};
    if (count == 8) return slots[i];
    return {74.f + 116.f * (i % 8), 380.f - 152.f * (i / 8)};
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
    if (run.nodeCount > core::kMaxMapNodes || run.reward.pending ||
        run.outcome != core::RunOutcome::Ongoing) return result;
    auto add = [&](Index i) {
        if (i < run.nodeCount && !run.nodes[i].cleared &&
            (result.empty() || result.front() != i)) result.push_back(i);
    };
    if (run.currentNode == core::kNoNode) {
        add(0);
        add(1);
    } else if (run.currentNode < run.nodeCount && run.nodes[run.currentNode].cleared) {
        EachNext(run, run.currentNode, add);
    }
    return result;
}

const char* Title(Index kind) {
    switch (static_cast<core::NodeKind>(kind)) {
    case core::NodeKind::Battle: return "战斗";
    case core::NodeKind::Treasure: return "宝箱";
    case core::NodeKind::Boss: return "首领";
    }
    return "未知";
}

class AdventureMap final : public Scene {
    std::vector<Index> choices_;
    Index count_ = 0;
    size_t selected_ = 0;
    DrawNode* frame_ = nullptr;
    std::function<void(Index)> enter_;
    std::function<void()> quit_;
    Clock::time_point ready_{};
    const Rect confirm_{614,30,166,54};
    const Rect back_{798,30,132,54};

    void Text(const std::string& s, Vec2 at, float size, Color3B color) {
        auto* label = Label::createWithTTF(s, "fonts/NotoSansSC-Regular.otf", size);
        if (!label) return;
        label->setColor(color);
        label->setPosition(at);
        addChild(label);
    }

    void Focus() {
        if (choices_.empty()) return;
        const auto p = Position(choices_[selected_], count_);
        frame_->clear();
        for (int n = 0; n < 3; ++n) {
            const Vec2 d(54.f + n, 52.f + n);
            frame_->drawRect(p - d, p + d, Color4F(Color4B(232,189,93,255)));
        }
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
                const auto c = Position(choices_[n], count_);
                if (Rect(c.x - 52, c.y - 50, 104, 100).containsPoint(p)) {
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
        count_ = run.nodeCount <= core::kMaxMapNodes ? run.nodeCount : 0;
        choices_ = Choices(run);
        enter_ = enter;
        quit_ = quit;
        const Color3B muted{177,168,152}, jade{138,221,192};
        art::Backdrop(*this, art::kMap);
        art::Panel(*this, {480,300}, {960,600}, {18,13,10,106});
        art::Panel(*this, {480,544}, {916,76});
        Text("冒险地图", {131,544}, 32, art::kFocus);
        // All routes in this chapter visit six nodes, including treasure.
        int cleared = 0;
        for (Index i = 0; i < count_; ++i) {
            if (run.nodes[i].cleared) ++cleared;
        }
        Text("进度  " + std::to_string(cleared) + "/6", {325,544}, 21, jade);
        Text("生命  " + std::to_string(run.hp) + " / " + std::to_string(run.maxHp) +
             "       牌组  " + std::to_string(run.deckCount) +
             "       遗物  " + std::to_string(run.relicCount), {660,544}, 21, art::kText);

        auto* roads = DrawNode::create();
        addChild(roads);
        for (Index i = 0; i < count_; ++i) {
            EachNext(run, i, [&](Index j) {
                const bool active = i == run.currentNode &&
                    std::find(choices_.begin(), choices_.end(), j) != choices_.end();
                roads->drawSegment(Position(i,count_), Position(j,count_), 2.f,
                    active ? Color4F(Color4B(232,189,93,255)) : Color4F(0.62f,0.55f,0.43f,1.f));
            });
        }
        for (Index i = 0; i < count_; ++i) {
            const auto& node = run.nodes[i];
            const auto p = Position(i,count_);
            const auto it = std::find(choices_.begin(), choices_.end(), i);
            const bool open = it != choices_.end();
            if (open && i == focus) selected_ = static_cast<size_t>(it - choices_.begin());
            const bool here = i == run.currentNode;
            const auto color = here || node.cleared ? jade : open ? art::kFocus : muted;
            art::Panel(*this, p, {104,100}, open ? Color4B(77,47,22,250) : art::kPanel);
            Text("第" + std::to_string(node.layer + 1) + "层", p + Vec2(0,31), 15, muted);
            Text(Title(node.kind), p, 23, color);
            Text(here ? (node.cleared ? "当前·完成" : "当前位置") :
                 node.cleared ? "已完成" : open ? "可进入" : "不可达",
                 p - Vec2(0,31), 16, color);
        }
        frame_ = DrawNode::create();
        addChild(frame_);
        Focus();
        art::Panel(*this, {480,57}, {916,76});
        const bool enabled = enter_ && !choices_.empty();
        const char* hint = run.outcome != core::RunOutcome::Ongoing ? "章节已结束" :
            run.reward.pending ? "请先领取奖励" : !enabled ? "暂无可进入的节点" :
            "W / A 上一处     S / D 下一处     或点击节点选择";
        Text(hint, {308,57}, 18, art::kText);
        art::Panel(*this, {697,57}, confirm_.size, enabled ?
                   Color4B(107,68,25,255) : Color4B(49,44,40,255));
        Text("进入  F / Enter", {697,57}, 18, enabled ? art::kFocus : muted);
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
