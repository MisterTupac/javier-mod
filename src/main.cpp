#include <Geode/Geode.hpp>
#include <Geode/modify/GameLevelManager.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>

using namespace geode::prelude;

// Javier — новый главный уровень сразу после Dash.
// Slot 23 (в 2.209 заглушка "coming soon" для Explorers): подменяем и данные,
// и вставляем свою страницу в скролл сразу после Dash (ID 22).
constexpr int JAVIER_LEVEL_ID = 23;
constexpr int DASH_LEVEL_ID = 22;

static GJGameLevel* createJavierLevel(bool dontGetLevelString) {
    auto level = GJGameLevel::create();
    level->m_levelID = JAVIER_LEVEL_ID;
    level->m_levelName = "Javier";
    level->m_creatorName = "RobTop";
    level->m_levelType = GJLevelType::Main;
    level->m_difficulty = GJDifficulty::Demon;
    level->m_demon = true;
    level->m_demonDifficulty = 5; // Extreme Demon
    level->m_stars = 10;
    level->m_coins = 3;
    level->m_audioTrack = 21; // трек Dash (официальный саундтрек)

    if (!dontGetLevelString) {
        auto path = Mod::get()->getResourcesDir() / "javier.txt";
        auto data = file::readString(path);
        if (data.isOk()) {
            level->m_levelString = data.unwrap();
        } else {
            log::error("Javier: failed to load javier.txt: {}", data.unwrapErr());
        }
    }
    return level;
}

class $modify(JavierLevelManager, GameLevelManager) {
    GJGameLevel* getMainLevel(int levelID, bool dontGetLevelString) {
        if (levelID == JAVIER_LEVEL_ID) {
            return createJavierLevel(dontGetLevelString);
        }
        return GameLevelManager::getMainLevel(levelID, dontGetLevelString);
    }
};

class $modify(JavierSelectLayer, LevelSelectLayer) {
    bool init(int page) {
        if (!LevelSelectLayer::init(page)) return false;
        this->insertJavierPage();
        return true;
    }

    // Ищем скролл по типу, а не по childID — ID могут отличаться между версиями.
    BoomScrollLayer* findScroll(CCNode* node) {
        if (!node) return nullptr;
        if (auto scroll = typeinfo_cast<BoomScrollLayer*>(node)) return scroll;
        auto children = node->getChildren();
        if (!children) return nullptr;
        for (size_t i = 0; i < children->count(); i++) {
            auto found = this->findScroll(static_cast<CCNode*>(children->objectAtIndex(i)));
            if (found) return found;
        }
        return nullptr;
    }

    void insertJavierPage() {
        auto scroll = this->findScroll(this);
        if (!scroll) {
            log::warn("Javier: scroll layer not found");
            return;
        }
        auto objs = scroll->m_dynamicObjects;
        if (!objs || objs->count() == 0) {
            log::warn("Javier: dynamic objects empty");
            return;
        }
        // Уже вставлен?
        for (size_t i = 0; i < objs->count(); i++) {
            if (auto lvl = typeinfo_cast<GJGameLevel*>(objs->objectAtIndex(i))) {
                if (lvl->m_levelID == JAVIER_LEVEL_ID) return;
            }
        }
        auto javier = GameLevelManager::sharedState()->getMainLevel(JAVIER_LEVEL_ID, false);
        if (!javier) {
            log::error("Javier: failed to resolve level object");
            return;
        }
        // Вставляем строго после Dash (22). Если Dash не нашли — в конец.
        int insertAt = static_cast<int>(objs->count());
        for (size_t i = 0; i < objs->count(); i++) {
            if (auto lvl = typeinfo_cast<GJGameLevel*>(objs->objectAtIndex(i))) {
                if (lvl->m_levelID == DASH_LEVEL_ID) {
                    insertAt = static_cast<int>(i) + 1;
                    break;
                }
            }
        }
        objs->insertObject(javier, insertAt);
        scroll->updatePages();
        log::info("Javier: page inserted at index {}", insertAt);
    }
};
