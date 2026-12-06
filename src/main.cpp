#include <Geode/Geode.hpp>
#include <Geode/modify/GameLevelManager.hpp>
#include <Geode/modify/LevelPage.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

// Javier — главный уровень в слоте 24, сразу после заглушки 23.
// v1.0.15: объект подменяется во ВСЕХ точках заполнения страниц,
// красный фон только на видимой странице Javier (без борьбы с игрой),
// страховка на входе в уровень.
constexpr int JAVIER_LEVEL_ID = 24;
constexpr int PREV_LEVEL_ID = 23; // вставляем сразу после него (заглушка "coming soon")
constexpr int DASH_LEVEL_ID = 22; // запасной ориентир
constexpr int JAVIER_SONG_ID = 508054; // At The Speed Of Light (Newgrounds)

// Индекс страницы Javier в скролле. -1 = пока неизвестен (нужен только для лога).
static int g_javierPageIndex = -1;

static void fillJavier(GJGameLevel* level) {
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
}

static GJGameLevel* createFullJavier() {
    auto level = GJGameLevel::create();
    fillJavier(level);
    return level;
}

static bool isOurJavier(GJGameLevel* level) {
    return level && level->m_levelID == JAVIER_LEVEL_ID
        && level->m_levelName == "Javier";
}

class $modify(JavierLevelManager, GameLevelManager) {
    GJGameLevel* getMainLevel(int levelID, bool dontGetLevelString) {
        (void)dontGetLevelString; // строку грузим ВСЕГДА
        if (levelID == JAVIER_LEVEL_ID) {
            return createFullJavier();
        }
        return GameLevelManager::getMainLevel(levelID, dontGetLevelString);
    }
};

// Если игра обновляет страницу слота 24 заглушкой — подменяем нашим полным объектом.
class $modify(JavierLevelPage, LevelPage) {
    void updateDynamicPage(GJGameLevel* level) {
        if (level && level->m_levelID == JAVIER_LEVEL_ID && !isOurJavier(level)) {
            LevelPage::updateDynamicPage(createFullJavier());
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

    // Главная точка заполнения страниц: через неё проходит КАЖДАЯ страница
    // при построении и обновлении. Заглушку слота 24 меняем на полный объект.
    // Красный фон — только если это видимая страница Javier (без борьбы с игрой).
    void updatePageWithObject(CCObject* layer, CCObject* object) {
        GJGameLevel* useObj = nullptr;
        if (auto lvl = typeinfo_cast<GJGameLevel*>(object)) {
            if (lvl->m_levelID == JAVIER_LEVEL_ID) {
                useObj = isOurJavier(lvl) ? lvl : createFullJavier();
            }
        }
        LevelSelectLayer::updatePageWithObject(layer, useObj ? (CCObject*)useObj : object);
        if (useObj) this->maybePaintJavierBg();
    }

    // Красный фон только на видимой странице Javier. Остальное не трогаем.
    void maybePaintJavierBg() {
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

    void ensureJavierPage() {
        auto scroll = this->findScroll(this);
        if (!scroll || !scroll->m_dynamicObjects || scroll->m_dynamicObjects->count() == 0) {
            log::warn("Javier: scroll layer not found");
            return;
        }
        auto objs = scroll->m_dynamicObjects;
        bool changed = false;

        // 1) Убрать чужие записи слота 24 (заглушки "coming soon", дубли).
        for (int i = static_cast<int>(objs->count()) - 1; i >= 0; --i) {
            auto lvl = typeinfo_cast<GJGameLevel*>(objs->objectAtIndex(static_cast<unsigned int>(i)));
            if (lvl && lvl->m_levelID == JAVIER_LEVEL_ID && !isOurJavier(lvl)) {
                objs->removeObjectAtIndex(static_cast<unsigned int>(i));
                changed = true;
                log::info("Javier: removed stale slot-24 entry at {}", i);
            }
        }

        // 2) Наш Javier должен быть ровно один; нет — вставить сразу после слота 23.
        int ours = 0;
        int prevAt = -1;
        int dashAt = -1;
        for (size_t i = 0; i < objs->count(); i++) {
            auto lvl = typeinfo_cast<GJGameLevel*>(objs->objectAtIndex(static_cast<unsigned int>(i)));
            if (!lvl) continue;
            if (isOurJavier(lvl)) ours++;
            if (lvl->m_levelID == PREV_LEVEL_ID) prevAt = static_cast<int>(i);
            if (lvl->m_levelID == DASH_LEVEL_ID) dashAt = static_cast<int>(i);
        }
        if (ours == 0) {
            auto javier = GameLevelManager::sharedState()->getMainLevel(JAVIER_LEVEL_ID, false);
            int insertAt = (prevAt >= 0) ? prevAt + 1
                : (dashAt >= 0) ? dashAt + 1
                : static_cast<int>(objs->count());
            objs->insertObject(javier, insertAt);
            changed = true;
            log::info("Javier: page inserted at index {}", insertAt);
        }

        if (changed) scroll->updatePages();

        // 3) Наш объект в списке (для привязки страниц).
        GJGameLevel* oursObj = nullptr;
        g_javierPageIndex = -1;
        for (size_t i = 0; i < objs->count(); i++) {
            auto lvl = typeinfo_cast<GJGameLevel*>(objs->objectAtIndex(static_cast<unsigned int>(i)));
            if (isOurJavier(lvl)) {
                oursObj = lvl;
                g_javierPageIndex = static_cast<int>(i);
                break;
            }
        }

        // 4) Привязать страницу к полному объекту напрямую.
        // updatePages может переиспользовать ноды LevelPage со старым m_level
        // (заглушка): баннер тогда правильный, а играет пустышка
        // (синяя сетка, серый пол, тишина). Ищем по ВСЕМ страницам.
        if (oursObj && scroll->m_pages) {
            for (size_t i = 0; i < scroll->m_pages->count(); i++) {
                auto pg = typeinfo_cast<LevelPage*>(
                    scroll->m_pages->objectAtIndex(static_cast<unsigned int>(i)));
                if (!pg) continue;
                auto cur = pg->m_level;
                if (cur && cur->m_levelID == JAVIER_LEVEL_ID && !isOurJavier(cur)) {
                    pg->m_level = oursObj;
                    pg->updateDynamicPage(oursObj);
                    log::info("Javier: rebound stale page {}", i);
                }
            }
        }
        this->maybePaintJavierBg();
        log::info("Javier v1.0.15: page {}", g_javierPageIndex);
    }
};

// Последняя страховка: на входе в уровень строка обязана быть на месте.
// Если объект пришёл пустой — грузим прямо здесь.
// Имя "Javier [FIXED]" в паузе = объект пришёл пустой (доложишь — буду знать).
class $modify(JavierPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (level && level->m_levelID == JAVIER_LEVEL_ID && level->m_levelString.empty()) {
            auto path = Mod::get()->getResourcesDir() / "javier.txt";
            auto data = file::readString(path);
            if (data.isOk()) {
                level->m_levelString = data.unwrap();
                level->m_levelName = "Javier [FIXED]";
                log::info("Javier: rescued empty string at PlayLayer, {} bytes",
                    level->m_levelString.size());
            } else {
                level->m_levelName = "Javier [NOFILE]";
                log::error("Javier: javier.txt missing at PlayLayer!");
            }
        }
        return PlayLayer::init(level, dontCreateObjects);
    }
};
