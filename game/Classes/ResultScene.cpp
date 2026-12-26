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
        auto* label = Label::createWithTTF(text, art::kDisplayFont, size);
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
        const Vec2 center(box.getMidX(),box.getMidY());
        for (float d : {-1.f,1.f}) {
            auto p = center + Vec2(d*117,0);
            border_->drawTriangle(p,p+Vec2(d*12,8),p+Vec2(d*12,-8),{1,0.84f,0.4f,1});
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
        mouse->onMouseMove = [this](EventMouse* e) {
            const Vec2 p(e->getCursorX(),e->getCursorY());
            if (restartBox_.containsPoint(p)) Select(false);
            else if (menuBox_.containsPoint(p)) Select(true);
        };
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
        const bool won = run.outcome == core::RunOutcome::Victory;
        const bool lost = run.outcome == core::RunOutcome::Defeat;
        const Color3B muted{237,204,161};
        art::Hall(*this,won);
        art::Title(*this,won ? "胜  利" : lost ? "战  败" : "冒险中",won);
        art::Hero(*this,run.characterId,{131,233},{222,320});
        art::Place(*this,won ? "art/PROP-open.png" : "art/PROP-fire.png",{829,225},{215,304});
        const char* labels[] = {"累计回合","剩余生命","牌组","遗物"};
        const int values[] = {static_cast<int>(run.stats.roundsPlayed),run.hp,run.deckCount,run.relicCount};
        for (int i=0;i<4;++i) {
            const float x = 300.f+120*i;
            if (i) art::Panel(*this,{x-60,301},{1,54},{189,137,65,185});
            Text(labels[i],{x,329},18,muted);
            Text(std::to_string(values[i]),{x,284},36,art::kText);
        }
        for (bool isMenu : {false, true}) {
            const auto& box = isMenu ? menuBox_ : restartBox_;
            const Vec2 center(box.getMidX(), box.getMidY());
            art::Banner(*this,center,box.size.width,box.size.height);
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
