#include "HubPopup.hpp"

using namespace geode::prelude;

namespace {
    constexpr float POPUP_W = 440.f;
    constexpr float POPUP_H = 290.f;
    constexpr float LIST_W = 390.f;
    constexpr float LIST_H = 190.f;
    constexpr float ROW_H = 58.f;

    std::string shorten(std::string s, size_t max) {
        if (s.size() > max) {
            s.resize(max - 3);
            s += "...";
        }
        return s;
    }

    int stateOrder(HubState s) {
        switch (s) {
            case HubState::UpdateAvailable: return 0;
            case HubState::NotInstalled: return 1;
            case HubState::PendingRestart: return 2;
            case HubState::Busy: return 2;
            case HubState::Installed: return 3;
        }
        return 4;
    }
}

HubPopup* HubPopup::create() {
    auto ret = new HubPopup();
    if (ret->initAnchored(POPUP_W, POPUP_H)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool HubPopup::setup() {
    this->setTitle("Mod Launcher");
    auto size = m_mainLayer->getContentSize();

    // Fondo de la lista
    auto bg = CCScale9Sprite::create("square02b_001.png", {0, 0, 80, 80});
    bg->setColor({0, 0, 0});
    bg->setOpacity(90);
    bg->setScale(.7f);
    bg->setContentSize({LIST_W / .7f, LIST_H / .7f});
    bg->setPosition({size.width / 2, size.height / 2 + 5.f});
    m_mainLayer->addChild(bg);

    // Lista con scroll
    m_list = ScrollLayer::create({LIST_W, LIST_H});
    m_list->setPosition({(size.width - LIST_W) / 2, size.height / 2 + 5.f - LIST_H / 2});
    m_mainLayer->addChild(m_list);

    // Estado (cargando / error / vacío)
    m_status = CCLabelBMFont::create("Cargando...", "bigFont.fnt");
    m_status->setScale(.5f);
    m_status->setPosition({size.width / 2, size.height / 2 + 5.f});
    m_mainLayer->addChild(m_status, 5);

    // Botón de recargar (arriba a la derecha)
    auto reloadSpr = CCSprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
    reloadSpr->setScale(.7f);
    auto reloadBtn = CCMenuItemSpriteExtra::create(reloadSpr, this, menu_selector(HubPopup::onReload));
    reloadBtn->setPosition({size.width - 22.f, size.height - 22.f});
    m_buttonMenu->addChild(reloadBtn);

    // Pie con botones
    m_footer = CCMenu::create();
    m_footer->setPosition({size.width / 2, 24.f});
    m_footer->setContentSize({LIST_W, 30.f});
    m_mainLayer->addChild(m_footer);

    auto updateSpr = ButtonSprite::create("Actualizar todo", 120, true, "bigFont.fnt", "GJ_button_02.png", 28.f, .6f);
    m_updateAllBtn = CCMenuItemSpriteExtra::create(updateSpr, this, menu_selector(HubPopup::onUpdateAll));
    m_updateAllBtn->setPosition({-110.f, 0.f});
    m_footer->addChild(m_updateAllBtn);

    auto restartSpr = ButtonSprite::create("Reiniciar juego", 120, true, "bigFont.fnt", "GJ_button_01.png", 28.f, .6f);
    m_restartBtn = CCMenuItemSpriteExtra::create(restartSpr, this, menu_selector(HubPopup::onRestart));
    m_restartBtn->setPosition({110.f, 0.f});
    m_footer->addChild(m_restartBtn);

    this->refreshFooter();
    this->reload();
    return true;
}

void HubPopup::reload() {
    m_status->setString("Cargando...");
    m_status->setVisible(true);
    m_list->m_contentLayer->removeAllChildren();

    HubManager::get()->fetchIndex([self = WeakRef<HubPopup>(this)](Result<> result) {
        if (auto popup = self.lock()) {
            popup->onIndex(std::move(result));
        }
    });
}

void HubPopup::onIndex(Result<> result) {
    if (!result) {
        m_status->setString(fmt::format("Error: {}", result.unwrapErr()).c_str());
        m_status->setScale(.4f);
        m_status->setVisible(true);
        return;
    }
    m_status->setScale(.5f);
    this->rebuildList();
}

void HubPopup::rebuildList() {
    auto* mgr = HubManager::get();
    m_shown = mgr->mods();

    // Primero actualizaciones, luego no instalados, luego instalados
    std::stable_sort(m_shown.begin(), m_shown.end(), [mgr](HubMod const& a, HubMod const& b) {
        auto oa = stateOrder(mgr->stateOf(a));
        auto ob = stateOrder(mgr->stateOf(b));
        if (oa != ob) return oa < ob;
        return a.name < b.name;
    });

    auto content = m_list->m_contentLayer;
    content->removeAllChildren();

    if (m_shown.empty()) {
        m_status->setString("El hub no tiene mods todavía");
        m_status->setVisible(true);
        this->refreshFooter();
        return;
    }
    m_status->setVisible(false);

    content->setLayout(
        ColumnLayout::create()
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::End)
            ->setAutoGrowAxis(LIST_H)
            ->setGap(4.f)
    );

    for (size_t i = 0; i < m_shown.size(); i++) {
        auto const& mod = m_shown[i];
        auto state = mgr->stateOf(mod);

        auto row = CCNode::create();
        row->setContentSize({LIST_W, ROW_H});
        row->setAnchorPoint({.5f, .5f});

        auto rowBg = CCScale9Sprite::create("square02b_001.png", {0, 0, 80, 80});
        rowBg->setColor({40, 40, 40});
        rowBg->setOpacity(140);
        rowBg->setScale(.5f);
        rowBg->setContentSize({LIST_W * 2.f, ROW_H * 2.f});
        rowBg->setPosition({LIST_W / 2, ROW_H / 2});
        row->addChild(rowBg);

        auto name = CCLabelBMFont::create(shorten(mod.name, 32).c_str(), "bigFont.fnt");
        name->setAnchorPoint({0.f, .5f});
        name->setPosition({10.f, ROW_H - 14.f});
        name->limitLabelWidth(200.f, .5f, .2f);
        row->addChild(name);

        auto meta = CCLabelBMFont::create(
            fmt::format("por {}  -  {}", mod.developer.empty() ? "?" : mod.developer, mod.version).c_str(),
            "goldFont.fnt"
        );
        meta->setAnchorPoint({0.f, .5f});
        meta->setPosition({10.f, ROW_H - 30.f});
        meta->limitLabelWidth(200.f, .4f, .2f);
        row->addChild(meta);

        auto desc = CCLabelBMFont::create(shorten(mod.description, 70).c_str(), "chatFont.fnt");
        desc->setAnchorPoint({0.f, .5f});
        desc->setPosition({10.f, 11.f});
        desc->setColor({200, 200, 200});
        desc->limitLabelWidth(LIST_W - 130.f, .6f, .3f);
        row->addChild(desc);

        // Botón de acción
        char const* label = "Instalar";
        char const* tex = "GJ_button_01.png";
        bool enabled = true;
        switch (state) {
            case HubState::NotInstalled: break;
            case HubState::UpdateAvailable: label = "Actualizar"; tex = "GJ_button_02.png"; break;
            case HubState::Installed: label = "Instalado"; tex = "GJ_button_04.png"; enabled = false; break;
            case HubState::PendingRestart: label = "Reiniciar"; tex = "GJ_button_04.png"; enabled = false; break;
            case HubState::Busy: label = "..."; tex = "GJ_button_04.png"; enabled = false; break;
        }

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        menu->setContentSize(row->getContentSize());
        auto spr = ButtonSprite::create(label, 80, true, "bigFont.fnt", tex, 26.f, .55f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(HubPopup::onAction));
        btn->setTag(static_cast<int>(i));
        btn->setEnabled(enabled);
        if (!enabled) spr->setColor({150, 150, 150});
        btn->setPosition({LIST_W - 52.f, ROW_H / 2});
        menu->addChild(btn);
        row->addChild(menu);

        content->addChild(row);
    }

    content->updateLayout();
    m_list->scrollToTop();
    this->refreshFooter();
}

void HubPopup::refreshFooter() {
    auto* mgr = HubManager::get();
    m_updateAllBtn->setVisible(mgr->updatesAvailable() > 0);
    m_updateAllBtn->setEnabled(mgr->updatesAvailable() > 0);
    m_restartBtn->setVisible(mgr->pendingRestart() > 0);
    m_restartBtn->setEnabled(mgr->pendingRestart() > 0);
}

void HubPopup::installMod(HubMod const& mod) {
    HubManager::get()->install(mod, [self = WeakRef<HubPopup>(this), name = mod.name](Result<> result) {
        if (result) {
            Notification::create(fmt::format("{} descargado. Reinicia el juego.", name), NotificationIcon::Success)->show();
        } else {
            FLAlertLayer::create("Error al instalar", fmt::format("<cy>{}</c>: {}", name, result.unwrapErr()), "OK")->show();
        }
        if (auto popup = self.lock()) {
            popup->rebuildList();
        }
    });
}

void HubPopup::onAction(CCObject* sender) {
    auto idx = static_cast<size_t>(static_cast<CCNode*>(sender)->getTag());
    if (idx >= m_shown.size()) return;
    this->installMod(m_shown[idx]);
    this->rebuildList();  // muestra el estado "..."
}

void HubPopup::onUpdateAll(CCObject*) {
    auto* mgr = HubManager::get();
    for (auto const& mod : mgr->mods()) {
        if (mgr->stateOf(mod) == HubState::UpdateAvailable) {
            this->installMod(mod);
        }
    }
    this->rebuildList();
}

void HubPopup::onRestart(CCObject*) {
    createQuickPopup(
        "Reiniciar",
        "Se cerrará y volverá a abrir Geometry Dash para aplicar los cambios. ¿Continuar?",
        "Cancelar", "Reiniciar",
        [](auto*, bool confirmed) {
            if (confirmed) utils::game::restart();
        }
    );
}

void HubPopup::onReload(CCObject*) {
    this->reload();
}
