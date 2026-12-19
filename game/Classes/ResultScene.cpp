#include "ResultScene.h"
#include "DemoArt.h"

#include <chrono>
#include <string>

namespace game {
namespace {
using namespace cocos2d;
using Key = EventKeyboard::KeyCode;
using Clock = std::chrono::steady_clock;

class ResultPage final : public Scene {
    std::function<void()> restart_, menu_;
    bool menuSelected_ = false;
    Clock::time_point ready_{};
    const Rect restartBox_{246,164,216,58};
    const Rect menuBox_{498,164,216,58};
    DrawNode* border_ = nullptr;

    void Text(const std::string& text, Vec2 at, float size, Color3B color) {
        auto* label = Label::createWithTTF(text, "fonts/NotoSansSC-Regular.otf", size);
        if (!label) return;
        label->setPosition(at);
        label->setColor(color);
        addChild(label);
    }

    void Select(bool menu) {
        menuSelected_ = menu;
        border_->clear();
        if (menu ? !menu_ : !restart_) return;
        const auto& box = menu ? menuBox_ : restartBox_;
        for (int i = 0; i < 3; ++i) {
            const Vec2 d(static_cast<float>(i), static_cast<float>(i));
            border_->drawRect(box.origin - d, Vec2(box.getMaxX(), box.getMaxY()) + d,
                              Color4F(Color4B(232,189,93,255)));
        }
    }

    void Activate(bool menu) {
        const auto now = Clock::now();
        if (now < ready_) return;
        // A callback can replace this scene immediately.
        auto callback = menu ? menu_ : restart_;
        if (!callback) return;
        Select(menu);
        ready_ = now + std::chrono::milliseconds(400);
        callback();
    }

    void BindInput() {
        auto* keys = EventListenerKeyboard::create();
        keys->onKeyPressed = [this](Key key, Event*) {
            if (key == Key::KEY_R) return Activate(true);
            if (key == Key::KEY_F || key == Key::KEY_ENTER) return Activate(menuSelected_);
            if (!restart_ || !menu_) return;
            if (key == Key::KEY_W || key == Key::KEY_A ||
                key == Key::KEY_S || key == Key::KEY_D) Select(!menuSelected_);
        };
        auto* mouse = EventListenerMouse::create();
        mouse->onMouseDown = [this](EventMouse* e) {
            if (e->getMouseButton() != EventMouse::MouseButton::BUTTON_LEFT) return;
            const Vec2 p(e->getCursorX(), e->getCursorY());
            if (restartBox_.containsPoint(p)) return Activate(false);
            if (menuBox_.containsPoint(p)) return Activate(true);
        };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, this);
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    }

public:
    CREATE_FUNC(ResultPage);

    void Build(const core::RunState& run, const std::function<void()>& restart,
               const std::function<void()>& menu) {
        restart_ = restart;
        menu_ = menu;
        art::Backdrop(*this, art::kResult);
        art::Panel(*this, {480,300}, {584,424});
        const Color3B muted{179,169,154};
        const bool won = run.outcome == core::RunOutcome::Victory;
        const bool lost = run.outcome == core::RunOutcome::Defeat;
        Text("冒险结算", {480,469}, 19, muted);
        Text(won ? "胜利" : lost ? "失败" : "冒险尚未结束", {480,409}, 48,
             won ? art::kFocus : lost ? Color3B(239,135,116) : art::kText);
        art::Panel(*this, {480,359}, {468,1}, Color4B(180,145,95,150));
        Text("累计回合", {354,327}, 19, muted);
        Text("剩余生命", {606,327}, 19, muted);
        Text(std::to_string(run.stats.roundsPlayed), {354,279}, 36, art::kText);
        Text(std::to_string(run.hp), {606,279}, 36, art::kText);
        for (bool isMenu : {false, true}) {
            const auto& box = isMenu ? menuBox_ : restartBox_;
            const Vec2 center(box.getMidX(), box.getMidY());
            art::Panel(*this, center, box.size, Color4B(77,47,22,250));
            Text(isMenu ? "回主菜单  R" : "再来一局", center, 21,
                 (isMenu ? menu_ : restart_) ? art::kText : muted);
        }
        Text("W A S D 切换     F / Enter 确认     或点击按钮", {480,122}, 16, art::kText);
        border_ = DrawNode::create();
        addChild(border_);
        Select(!restart_);
        BindInput();
    }
};
}  // namespace

cocos2d::Scene* CreateResultScene(const core::RunState& run,
                                  const std::function<void()>& onRestart,
                                  const std::function<void()>& onMenu) {
    auto* scene = ResultPage::create();
    if (scene) scene->Build(run, onRestart, onMenu);
    return scene;
}
}  // namespace game
