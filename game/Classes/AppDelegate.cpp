#include "AppDelegate.h"

#include <cocos2d.h>
#include <platform/desktop/CCGLViewImpl-desktop.h>

#include "Scenes.h"

namespace {

// The UI is laid out in a 960 x 600 design space.  Open a Full HD window and
// let SHOW_ALL scale that space uniformly (1.8x) to the full window height.
// This keeps every scene's coordinates and aspect ratio intact while making
// the four character cards readable on the initial screen.
constexpr int kWindowWidth = 1920;
constexpr int kWindowHeight = 1080;
constexpr int kDesignWidth = 960;
constexpr int kDesignHeight = 600;
static_assert(kWindowWidth > kDesignWidth && kWindowHeight > kDesignHeight);

}  // namespace

bool AppDelegate::applicationDidFinishLaunching() {
    auto* director = cocos2d::Director::getInstance();
    auto* view = cocos2d::GLViewImpl::createWithRect(
        "PDFinal", cocos2d::Rect(0, 0, kWindowWidth, kWindowHeight), 1.0f, true);
    if (!view) {
        return false;
    }
    director->setOpenGLView(view);
    view->setDesignResolutionSize(kDesignWidth, kDesignHeight, ResolutionPolicy::SHOW_ALL);
    director->setAnimationInterval(1.0f / 60.0f);
    cocos2d::FileUtils::getInstance()->addSearchPath("Resources", true);
    auto* scene = game::CreateMainMenu();
    if (!scene) {
        return false;
    }
    director->runWithScene(scene);
    if (verifyScenes_) {
        director->getScheduler()->schedule([this, director](float) {
            director->getScheduler()->unschedule("scene-smoke", this);
            scenesVerified_ = false;
            director->end();
        }, this, 0.0f, 0, 30.0f, false, "scene-timeout");
        game::VerifySceneRoutes(this, scenesVerified_);
    }
    return true;
}

void AppDelegate::applicationDidEnterBackground() {
    if (verifyScenes_) return;  // Keep the verification and timeout clocks running.
    cocos2d::Director::getInstance()->stopAnimation();
}

void AppDelegate::applicationWillEnterForeground() {
    if (verifyScenes_) return;
    cocos2d::Director::getInstance()->startAnimation();
}
