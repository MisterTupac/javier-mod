#include <Geode/Geode.hpp>
#include <Geode/modify/GameLevelManager.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>
#include <Geode/modify/LevelPage.hpp>

using namespace geode::prelude;

// Javier — главный уровень в слоте 23 (в 2.209 заглушка "coming soon").
// v1.0.9: без дебаг-попапа; один кэшированный объект; чистка дублей слота 23;
// красный фон только на странице Javier, на соседних возвращается обычный.
constexpr int JAVIER_LEVEL_ID = 23;
constexpr int DASH_LEVEL_ID = 22;
constexpr int JAVIER_SONG_ID = 508054; // At The Speed Of Light (Newgrounds)

// Индекс страницы Javier в скролле. -1 = пока неизвестен.
static int g_javierPageIndex = -1;
// Единственный объект Javier на всю сессию (один и тот же указатель везде).
static GJGameLevel* g_cachedJavier = nullptr;
// Исходный цвет фона (чтобы убирать красный на соседних страницах).
static bool g_bgInit = false;
static cocos2d::ccColor3B g_origBgColor{255, 255, 255};

static GJGameLevel* cachedJavier() {
    if (g_cachedJavier) return g_cachedJavier;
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
    level->retain(); // живёт всю сессию, везде один указатель
    g_cachedJavier = level;
    return level;
}

class $modify(JavierLevelManager, GameLevelManager) {
    GJGameLevel* getMainLevel(int levelID, bool dontGetLevelString) {
        (void)dontGetLevelString; // строка уже внутри кэшированного объекта
        if (levelID == JAVIER_LEVEL_ID) {
            return cachedJavier();
        }
        return GameLevelManager::getMainLevel(levelID, dontGetLevelString);
    }
};

// Любое обновление страницы слота 23 — только нашим объектом
// (лечит пустой баннер, если игра подсунет заглушку).
class $modify(JavierLevelPage, LevelPage) {
    void updateDynamicPage(GJGameLevel* level) {
        if (level && level->m_levelID == JAVIER_LEVEL_ID) {
            LevelPage::updateDynamicPage(cachedJavier());
            return;
        }
        LevelPage::updateDynamicPage(level);
    }
};

class $modify(JavierSelectLayer, LevelSelectLayer) {
    bool init(int page) {
        if (!LevelSelectLayer::init(page)) return false;
        this->ensureJavierPage();
        return true;
    }

    // Красный фон только на странице Javier, на соседних — исходный цвет.
    void scrollLayerMoved(cocos2d::CCPoint position) {
        LevelSelectLayer::scrollLayerMoved(position);
        this->applyBg();
    }

    void applyBg() {
        if (g_javierPageIndex < 0 || !this->m_backgroundSprite) return;
        auto scroll = this->findScroll(this);
        if (!scroll) return;
        if (scroll->m_page == g_javierPageIndex) {
            this->m_backgroundSprite->setColor(cocos2d::ccColor3B{255, 0, 0});
        } else if (g_bgInit) {
            this->m_backgroundSprite->setColor(g_origBgColor);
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

    void ensureJavierPage() {
        auto scroll = this->findScroll(this);
        if (!scroll || !scroll->m_dynamicObjects || scroll->m_dynamicObjects->count() == 0) {
            log::warn("Javier: scroll layer not found");
            return;
        }
        if (!g_bgInit && this->m_backgroundSprite) {
            g_origBgColor = this->m_backgroundSprite->getColor();
            g_bgInit = true;
        }
        auto objs = scroll->m_dynamicObjects;
        auto javier = cachedJavier();
        bool changed = false;

        // 1) Убрать чужие записи слота 23 (заглушки "coming soon", дубли).
        for (int i = static_cast<int>(objs->count()) - 1; i >= 0; --i) {
            auto lvl = typeinfo_cast<GJGameLevel*>(objs->objectAtIndex(static_cast<unsigned int>(i)));
            if (lvl && lvl->m_levelID == JAVIER_LEVEL_ID && lvl != javier) {
                objs->removeObjectAtIndex(static_cast<unsigned int>(i));
                changed = true;
                log::info("Javier: removed stale slot-23 entry at {}", i);
            }
        }

        // 2) Наш Javier — ровно один. Если его нет — вставить строго после Dash.
        int javierCount = 0;
        int dashAt = -1;
        for (size_t i = 0; i < objs->count(); i++) {
            auto lvl = typeinfo_cast<GJGameLevel*>(objs->objectAtIndex(static_cast<unsigned int>(i)));
            if (!lvl) continue;
            if (lvl == javier) javierCount++;
            if (lvl->m_levelID == DASH_LEVEL_ID) dashAt = static_cast<int>(i);
        }
        if (javierCount > 1) {
            bool kept = false;
            for (int i = static_cast<int>(objs->count()) - 1; i >= 0; --i) {
                if (objs->objectAtIndex(static_cast<unsigned int>(i)) == javier) {
                    if (!kept) {
                        kept = true;
                    } else {
                        objs->removeObjectAtIndex(static_cast<unsigned int>(i));
                        changed = true;
                    }
                }
            }
        } else if (javierCount == 0) {
            int insertAt = (dashAt >= 0) ? dashAt + 1 : static_cast<int>(objs->count());
            objs->insertObject(javier, insertAt);
            changed = true;
            log::info("Javier: page inserted at index {}", insertAt);
        }

        if (changed) scroll->updatePages();

        // 3) Актуальный индекс страницы Javier.
        g_javierPageIndex = -1;
        for (size_t i = 0; i < objs->count(); i++) {
            if (objs->objectAtIndex(static_cast<unsigned int>(i)) == javier) {
                g_javierPageIndex = static_cast<int>(i);
                break;
            }
        }
        log::info("Javier v1.0.9: page {}", g_javierPageIndex);
        this->applyBg();
    }
};
