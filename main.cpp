#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <vector>
#include <cmath>

using namespace geode::prelude;

std::vector<double> g_macroClicks;
std::vector<double> g_playerRealClicks;
double g_levelTime = 0.0;
bool g_isInternalBotClick = false;

// --- 1. IL MINI-MENU POPUP (Solo pulsante Attiva / Disattiva) ---
class MacroAccuracyPopup : public geode::Popup<> {
protected:
    CCMenuItemToggler* m_toggleBtn = nullptr;
    CCLabelBMFont* m_statusLabel = nullptr;

    bool setup() override {
        this->setTitle("Macro Accuracy");

        auto winSize = m_mainLayer->getContentSize();
        bool isEnabled = Mod::get()->getSettingValue<bool>("enabled");

        // Testo stato
        m_statusLabel = CCLabelBMFont::create(
            isEnabled ? "Stato: ATTIVO" : "Stato: DISATTIVATO",
            "bigFont.fnt"
        );
        m_statusLabel->setScale(0.5f);
        m_statusLabel->setPosition({winSize.width / 2, winSize.height / 2 + 15.f});
        m_statusLabel->setColor(isEnabled ? ccColor3B{100, 255, 100} : ccColor3B{255, 100, 100});
        m_mainLayer->addChild(m_statusLabel);

        // Pulsante CheckBox (Toggle)
        m_toggleBtn = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(MacroAccuracyPopup::onToggle),
            0.85f
        );
        m_toggleBtn->toggle(isEnabled);
        m_toggleBtn->setPosition({winSize.width / 2, winSize.height / 2 - 20.f});
        m_buttonMenu->addChild(m_toggleBtn);

        return true;
    }

    void onToggle(CCObject*) {
        bool newState = !Mod::get()->getSettingValue<bool>("enabled");
        Mod::get()->setSettingValue<bool>("enabled", newState);

        m_statusLabel->setString(newState ? "Stato: ATTIVO" : "Stato: DISATTIVATO");
        m_statusLabel->setColor(newState ? ccColor3B{100, 255, 100} : ccColor3B{255, 100, 100});
    }

public:
    static MacroAccuracyPopup* create() {
        auto ret = new MacroAccuracyPopup();
        if (ret && ret->initAnchored(240.f, 140.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// --- 2. AGGIUNTA DEL PULSANTE NEL MENU DI PAUSA DEL LIVELLO ---
class $modify(MyPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        // Crea un pulsante stile GD con scritto "MA"
        auto spr = ButtonSprite::create("MA", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        spr->setScale(0.7f);

        auto btn = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(MyPauseLayer::onOpenMacroMenu)
        );

        // Lo posiziona nel menu a sinistra della schermata di pausa
        if (auto leftMenu = this->getChildByID("left-button-menu")) {
            leftMenu->addChild(btn);
            leftMenu->updateLayout();
        }
    }

    void onOpenMacroMenu(CCObject*) {
        MacroAccuracyPopup::create()->show();
    }
};

// --- 3. LOGICA DI BLOCCO INPUT E REGISTRAZIONE CLICK ---
class $modify(AccuracyGameLayer, GJBaseGameLayer) {
    void update(float dt) {
        GJBaseGameLayer::update(dt);
        if (this->m_player1 && !this->m_player1->m_isDead) {
            g_levelTime += dt;
        }
    }

    // Intercetta i tuoi click fisici
    void handleButton(bool down, int button, bool isPlayer1) {
        bool modEnabled = Mod::get()->getSettingValue<bool>("enabled");

        if (modEnabled && isPlayer1 && button == 1 && !g_isInternalBotClick) {
            if (down) {
                g_playerRealClicks.push_back(g_levelTime);
            }
            // Blocca l'input fisico: il gameplay della macro non viene toccato!
            return;
        }

        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

// Intercetta i click generati direttamente dalla macro (xdBot)
class $modify(AccuracyPlayerObject, PlayerObject) {
    void pushButton(PlayerButton button) {
        bool modEnabled = Mod::get()->getSettingValue<bool>("enabled");
        if (modEnabled && button == PlayerButton::Jump) {
            // Se siamo arrivati qui con la mod attiva, è stato il bot a premere
            g_macroClicks.push_back(g_levelTime);
        }
        PlayerObject::pushButton(button);
    }
};

// --- 4. CALCOLO ACCURACY A FINE LIVELLO ---
class $modify(AccuracyPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        g_macroClicks.clear();
        g_playerRealClicks.clear();
        g_levelTime = 0.0;
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        g_macroClicks.clear();
        g_playerRealClicks.clear();
        g_levelTime = 0.0;
    }

    void levelComplete() {
        PlayLayer::levelComplete();

        if (!Mod::get()->getSettingValue<bool>("enabled")) return;

        // Tolleranza di 50ms (0.05 secondi) per considerare un click sincronizzato
        double tolerance = 0.05;
        int matchedClicks = 0;

        for (double realClick : g_playerRealClicks) {
            for (double macroClick : g_macroClicks) {
                if (std::abs(realClick - macroClick) <= tolerance) {
                    matchedClicks++;
                    break;
                }
            }
        }

        int totalMacroClicks = g_macroClicks.size();
        double accuracy = 0.0;

        if (totalMacroClicks > 0) {
            accuracy = (static_cast<double>(matchedClicks) / totalMacroClicks) * 100.0;
            if (accuracy > 100.0) accuracy = 100.0;
        }

        std::string resultText = fmt::format(
            "Accuracy: <cg>{:.2f}%</c>\n"
            "Click sincronizzati: {}/{}\n"
            "Tuoi click totali: {}",
            accuracy, matchedClicks, totalMacroClicks, g_playerRealClicks.size()
        );

        FLAlertLayer::create("Macro Accuracy", resultText, "OK")->show();
    }
};