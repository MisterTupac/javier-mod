#include <Geode/Geode.hpp>
#include <Geode/modify/GameLevelManager.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>

using namespace geode::prelude;

// Javier — главный уровень в слоте 23 (в 2.209 заглушка "coming soon").
// Стратегия: ЗАМЕНЯЕМ объект слота 23 на месте, индексы страниц не сдвигаются,
// поэтому Tower и остальные страницы не ломаются.
constexpr int JAVIER_LEVEL_ID = 23;
constexpr int DASH_LEVEL_ID = 22;
constexpr int JAVIER_SONG_ID = 508054; // At The Speed Of Light (Newgrounds)

// Индекс страницы Javier в скролле (для красного фона). -1 = пока неизвестен.
static int g_javierPageIndex = -1;
static bool g_debugShown = false;

static GJGameLevel* createJavierLevel(bool dontGetLevelString) {
    (void)dontGetLevelString; // строку грузим ВСЕГДА: страница может перечитать объект без неё
    auto level = GJGameLevel::create();
    level->m_levelID = JAVIER_LEVEL_ID;
    level->m_levelName = "Javier";
    level->m_creatorName = "RobTop";
    level->m_levelType = GJLevelType::Main;
    level->m_difficulty = GJDifficulty::Harder; // HARDEN = красное лицо (оранжевое = обычный Hard)
    level->m_demon = false;
    level->m_demonDifficulty = 0;
    level->m_stars = 7; // Harder обычно 7★
    level->m_coins = 3;
    level->m_songID = JAVIER_SONG_ID; // кастомный трек с Newgrounds
    level->m_audioTrack = 0;

    auto path = Mod::get()->getResourcesDir() / "javier.txt";
    auto data = file::readString(path);
    if (data.isOk()) {
        level->m_levelString = data.unwrap();
        log::info("Javier: levelString loaded, {} bytes", level->m_levelString.size());
    } else {
        log::error("Javier: failed to load javier.txt: {}", data.unwrapErr());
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

    // Красный фон именно на странице Javier (перехват скролла, т.к. colorForPage не виртуальный).
    void scrollLayerMoved(cocos2d::CCPoint position) {
        LevelSelectLayer::scrollLayerMoved(position);
        if (g_javierPageIndex < 0 || !this->m_backgroundSprite) return;
        auto scroll = this->findScroll(this);
        if (scroll && scroll->m_page == g_javierPageIndex) {
            this->m_backgroundSprite->setColor(cocos2d::ccColor3B{255, 0, 0});
        }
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
        // Уже стоит наш уровень?
        for (size_t i = 0; i < objs->count(); i++) {
            if (auto lvl = typeinfo_cast<GJGameLevel*>(objs->objectAtIndex(i))) {
                if (lvl->m_levelID == JAVIER_LEVEL_ID && lvl->m_levelName == "Javier") {
                    g_javierPageIndex = static_cast<int>(i);
                    this->showDebugPopup(scroll, static_cast<GJGameLevel*>(objs->objectAtIndex(i)));
                    return;
                }
            }
        }
        auto javier = GameLevelManager::sharedState()->getMainLevel(JAVIER_LEVEL_ID, false);
        if (!javier) {
            log::error("Javier: failed to resolve level object");
            return;
        }
        // План А: заменить заглушку слота 23 на месте (без сдвига страниц).
        for (size_t i = 0; i < objs->count(); i++) {
            if (auto lvl = typeinfo_cast<GJGameLevel*>(objs->objectAtIndex(i))) {
                if (lvl->m_levelID == JAVIER_LEVEL_ID) {
                    objs->replaceObjectAtIndex(static_cast<unsigned int>(i), javier);
                    scroll->updatePages();
                    g_javierPageIndex = static_cast<int>(i);
                    log::info("Javier: replaced slot 23 at index {}", i);
                    this->showDebugPopup(scroll, javier);
                    return;
                }
            }
        }
        // План Б: слота 23 нет — вставляем строго после Dash (22), иначе в конец.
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
        g_javierPageIndex = insertAt;
        log::info("Javier: page inserted at index {}", insertAt);
        this->showDebugPopup(scroll, javier);
    }

    void showDebugPopup(BoomScrollLayer* scroll, GJGameLevel* lvl) {
        if (g_debugShown || !lvl) return;
        g_debugShown = true;
        std::string msg = fmt::format(
            "bytes: {} song: {} jpage: {}\n",
            lvl->m_levelString.size(), lvl->m_songID, g_javierPageIndex
        );
        // Дамп скролла: индекс | id уровня | имя | дверь Тауэра?
        auto objs = scroll ? scroll->m_dynamicObjects : nullptr;
        auto pages = scroll ? scroll->m_pages : nullptr;
        if (objs) {
            for (size_t i = 0; i < objs->count() && i < 40; i++) {
                std::string nm = "?";
                int id = -999;
                if (auto l = typeinfo_cast<GJGameLevel*>(objs->objectAtIndex(i))) {
                    id = l->m_levelID;
                    nm = l->m_levelName;
                    if (nm.size() > 12) nm = nm.substr(0, 12);
                }
                std::string door = "";
                if (pages && i < pages->count()) {
                    if (auto pg = typeinfo_cast<LevelPage*>(pages->objectAtIndex(i))) {
                        if (pg->m_secretDoor) door = " DOOR";
                    }
                }
                msg += fmt::format("{}:{}:{}{}\n", i, id, nm, door);
            }
        }
        FLAlertLayer::create("Javier v1.0.8", msg, "OK")->show();
    }
};
