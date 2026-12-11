#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>

#include "HubManager.hpp"
#include "HubPopup.hpp"

using namespace geode::prelude;

class $modify(HubMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        // Botón del launcher en el menú inferior
        auto spr = CircleButtonSprite::create(
            CCSprite::create("icon.png"_spr),
            CircleBaseColor::Green,
            CircleBaseSize::MediumAlt
        );
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(HubMenuLayer::onOpenHub));
        btn->setID("hub-button"_spr);

        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        }

        // Comprobación de actualizaciones una sola vez por sesión
        static bool checked = false;
        if (!checked && Mod::get()->getSettingValue<bool>("check-on-launch")) {
            checked = true;
            HubManager::get()->fetchIndex([](Result<> result) {
                if (!result) return;
                auto n = HubManager::get()->updatesAvailable();
                if (n > 0) {
                    Notification::create(
                        fmt::format("Mod Launcher: {} actualización(es) disponible(s)", n),
                        NotificationIcon::Info
                    )->show();
                }
            });
        }
        return true;
    }

    void onOpenHub(CCObject*) {
        HubPopup::create()->show();
    }
};
