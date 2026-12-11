#pragma once

#include <Geode/Geode.hpp>
#include "HubManager.hpp"

class HubPopup : public geode::Popup<> {
protected:
    geode::ScrollLayer* m_list = nullptr;
    cocos2d::CCLabelBMFont* m_status = nullptr;
    cocos2d::CCMenu* m_footer = nullptr;
    cocos2d::CCMenuItemSpriteExtra* m_updateAllBtn = nullptr;
    cocos2d::CCMenuItemSpriteExtra* m_restartBtn = nullptr;
    std::vector<HubMod> m_shown;

    bool setup() override;
    void reload();
    void onIndex(geode::Result<> result);
    void rebuildList();
    void refreshFooter();

    void onAction(cocos2d::CCObject* sender);
    void onUpdateAll(cocos2d::CCObject*);
    void onRestart(cocos2d::CCObject*);
    void onReload(cocos2d::CCObject*);

    void installMod(HubMod const& mod);

public:
    static HubPopup* create();
};
