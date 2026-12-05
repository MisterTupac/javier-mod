#include <Geode/Geode.hpp>
#include <Geode/modify/GameLevelManager.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>

using namespace geode::prelude;

// Javier — новый главный уровень сразу после Dash (слот 23).
// LevelString лежит в resources/javier.txt (gzip+base64, GD 2.2, ~82k объектов).
constexpr int JAVIER_LEVEL_ID = 23;

static GJGameLevel* createJavierLevel(bool dontGetLevelString) {
    auto level = GJGameLevel::create();
    level->m_levelID = JAVIER_LEVEL_ID;
    level->m_levelName = "Javier";
    level->m_creatorName = "RobTop";
    level->m_levelType = GJLevelType::Local;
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

        // Вставляем Javier в скролл главных уровней, перед последней страницей.
        // Обёрнуто в проверки, чтобы не крашить меню на разных платформах.
        if (auto scrollLayer = typeinfo_cast<BoomScrollLayer*>(this->getChildByID("level-scroll-layer"))) {
            if (scrollLayer->m_dynamicObjects) {
                auto javierLevel = GameLevelManager::sharedState()->getMainLevel(JAVIER_LEVEL_ID, true);
                if (javierLevel && scrollLayer->m_dynamicObjects->count() > 0) {
                    bool alreadyThere = false;
                    for (size_t i = 0; i < scrollLayer->m_dynamicObjects->count(); i++) {
                        if (auto lvl = typeinfo_cast<GJGameLevel*>(scrollLayer->m_dynamicObjects->objectAtIndex(i))) {
                            if (lvl->m_levelID == JAVIER_LEVEL_ID) {
                                alreadyThere = true;
                                break;
                            }
                        }
                    }
                    if (!alreadyThere) {
                        int insertIndex = static_cast<int>(scrollLayer->m_dynamicObjects->count()) - 1;
                        if (insertIndex < 0) insertIndex = 0;
                        scrollLayer->m_dynamicObjects->insertObject(javierLevel, insertIndex);
                        scrollLayer->updatePages();
                    }
                }
            }
        }
        return true;
    }
};
