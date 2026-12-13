#include "AppDelegate.h"

#include <cocos2d.h>
#include <platform/desktop/CCGLViewImpl-desktop.h>

#include "Scenes.h"

bool AppDelegate::applicationDidFinishLaunching() {
    auto* director = cocos2d::Director::getInstance();
    auto* view = cocos2d::GLViewImpl::createWithRect("PDFinal", cocos2d::Rect(0, 0, 960, 600));
    if (!view) {
        return false;
    }
    director->setOpenGLView(view);
    view->setDesignResolutionSize(960, 600, ResolutionPolicy::SHOW_ALL);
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
