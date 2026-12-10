#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Scrollbar.hpp>
#include <Geode/utils/web.hpp>

using namespace geode::prelude;

struct DemonEntry {
    std::string file;      // nombre del archivo en _list.json (sin .json)
    std::string name;
    std::string author;
    std::string verifier;
    int levelID = 0;
    bool ok = false;
};

class DemonListPopup : public Popup<> {
protected:
    static constexpr float POPUP_W = 400.f;
    static constexpr float POPUP_H = 280.f;
    static constexpr float LIST_W = 340.f;
    static constexpr float LIST_H = 205.f;
    static constexpr float ROW_H = 36.f;

    std::vector<DemonEntry> m_entries;
    EventListener<web::WebTask> m_listListener;
    std::vector<std::unique_ptr<EventListener<web::WebTask>>> m_levelListeners;
    size_t m_pending = 0;
    CCLabelBMFont* m_status = nullptr;

    std::string baseURL() {
        auto url = Mod::get()->getSettingValue<std::string>("data-url");
        while (!url.empty() && url.back() == '/') url.pop_back();
        return url;
    }

    bool setup() override {
        this->setTitle("Bodrio Demon List");

        m_status = CCLabelBMFont::create("Cargando lista...", "bigFont.fnt");
        m_status->setScale(.5f);
        m_mainLayer->addChildAtPosition(m_status, Anchor::Center);

        this->fetchList();
        return true;
    }

    void fail(std::string const& msg) {
        if (m_status) m_status->setString(msg.c_str());
    }

    // 1) Descarga _list.json (orden = ranking: el primero es el top 1)
    void fetchList() {
        m_listListener.bind([this](web::WebTask::Event* e) {
            auto res = e->getValue();
            if (!res) return;
            if (!res->ok()) {
                return this->fail(fmt::format("Error HTTP {}", res->code()));
            }
            auto json = res->json();
            if (!json) return this->fail("JSON invalido");

            auto arr = json.unwrap().asArray();
            if (!arr) return this->fail("_list.json no es una lista");

            for (auto const& v : arr.unwrap()) {
                auto s = v.asString();
                if (!s) continue; // saltar nulls
                DemonEntry en;
                en.file = s.unwrap();
                en.name = en.file;
                m_entries.push_back(std::move(en));
            }
            if (m_entries.empty()) return this->fail("La lista esta vacia");

            this->fetchLevels();
        });
        m_listListener.setFilter(web::WebRequest().get(this->baseURL() + "/_list.json"));
    }

    // 2) Descarga el JSON de cada nivel (en paralelo)
    void fetchLevels() {
        m_pending = m_entries.size();
        m_status->setString(fmt::format("Cargando niveles (0/{})...", m_pending).c_str());

        for (size_t i = 0; i < m_entries.size(); i++) {
            auto listener = std::make_unique<EventListener<web::WebTask>>();
            listener->bind([this, i](web::WebTask::Event* e) {
                auto res = e->getValue();
                if (!res) return;
                this->onLevel(i, res);
            });
            listener->setFilter(
                web::WebRequest().get(fmt::format("{}/{}.json", this->baseURL(), m_entries[i].file))
            );
            m_levelListeners.push_back(std::move(listener));
        }
    }

    void onLevel(size_t i, web::WebResponse* res) {
        auto& en = m_entries[i];
        if (res->ok()) {
            if (auto json = res->json()) {
                auto const v = json.unwrap();
                en.name = v["name"].asString().unwrapOr(en.file);
                en.author = v["author"].asString().unwrapOr("?");
                en.verifier = v["verifier"].asString().unwrapOr("?");
                en.levelID = static_cast<int>(v["id"].asInt().unwrapOr(0));
                en.ok = true;
            }
        }
        m_pending--;
        if (m_pending == 0) {
            this->buildList();
        } else {
            m_status->setString(
                fmt::format("Cargando niveles ({}/{})...", m_entries.size() - m_pending, m_entries.size()).c_str()
            );
        }
    }

    // 3) Dibuja la lista
    void buildList() {
        m_status->removeFromParent();
        m_status = nullptr;

        auto scroll = ScrollLayer::create({LIST_W, LIST_H});
        scroll->m_contentLayer->setLayout(
            ColumnLayout::create()
                ->setAxisReverse(true)
                ->setAxisAlignment(AxisAlignment::End)
                ->setAutoGrowAxis(LIST_H)
                ->setGap(4.f)
        );

        for (size_t i = 0; i < m_entries.size(); i++) {
            scroll->m_contentLayer->addChild(this->makeRow(i + 1, m_entries[i]));
        }
        scroll->m_contentLayer->updateLayout();
        scroll->scrollToTop();

        m_mainLayer->addChildAtPosition(scroll, Anchor::Center, {-LIST_W / 2, -LIST_H / 2 - 10.f});
        m_mainLayer->addChildAtPosition(
            Scrollbar::create(scroll), Anchor::Center, {LIST_W / 2 + 14.f, -10.f}
        );
    }

    CCNode* makeRow(size_t rank, DemonEntry const& e) {
        auto row = CCNode::create();
        row->setContentSize({LIST_W, ROW_H});

        auto bg = CCScale9Sprite::create("square02b_001.png", {0, 0, 80, 80});
        bg->setContentSize(row->getContentSize());
        bg->setAnchorPoint({0, 0});
        if (rank == 1)      { bg->setColor({255, 215, 0});   bg->setOpacity(150); }
        else if (rank == 2) { bg->setColor({192, 192, 192}); bg->setOpacity(150); }
        else if (rank == 3) { bg->setColor({205, 127, 50});  bg->setOpacity(150); }
        else                { bg->setColor({0, 0, 0});       bg->setOpacity(100); }
        row->addChild(bg);

        auto rankLbl = CCLabelBMFont::create(fmt::format("#{}", rank).c_str(), "goldFont.fnt");
        rankLbl->limitLabelWidth(40.f, .7f, .3f);
        rankLbl->setPosition({26.f, ROW_H / 2});
        row->addChild(rankLbl);

        auto nameLbl = CCLabelBMFont::create(e.name.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({0, .5f});
        nameLbl->setPosition({52.f, ROW_H / 2 + 6.f});
        limitNodeWidth(nameLbl, LIST_W - 52.f - 70.f, .55f, .2f);
        row->addChild(nameLbl);

        if (e.ok) {
            auto infoLbl = CCLabelBMFont::create(
                fmt::format("por {}  |  verif: {}", e.author, e.verifier).c_str(), "chatFont.fnt"
            );
            infoLbl->setAnchorPoint({0, .5f});
            infoLbl->setPosition({52.f, ROW_H / 2 - 8.f});
            limitNodeWidth(infoLbl, LIST_W - 52.f - 70.f, .6f, .3f);
            infoLbl->setOpacity(200);
            row->addChild(infoLbl);

            if (e.levelID > 0) {
                auto spr = ButtonSprite::create("Ver", "goldFont.fnt", "GJ_button_01.png", .8f);
                spr->setScale(.7f);
                auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(DemonListPopup::onView));
                btn->setTag(e.levelID);

                auto menu = CCMenu::create();
                menu->setPosition({0, 0});
                btn->setPosition({LIST_W - 34.f, ROW_H / 2});
                menu->addChild(btn);
                row->addChild(menu);
            }
        }
        return row;
    }

    // Abre el nivel buscandolo por ID en el navegador de niveles
    void onView(CCObject* sender) {
        int id = static_cast<CCNode*>(sender)->getTag();
        auto search = GJSearchObject::create(SearchType::Search, std::to_string(id));
        auto scene = LevelBrowserLayer::scene(search);
        CCDirector::get()->pushScene(CCTransitionFade::create(.5f, scene));
    }

public:
    static DemonListPopup* create() {
        auto ret = new DemonListPopup();
        if (ret->initAnchored(POPUP_W, POPUP_H)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

#include <Geode/modify/MenuLayer.hpp>
class $modify(BodrioMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto spr = CircleButtonSprite::createWithSpriteFrameName(
            "diffIcon_06_btn_001.png", .9f, CircleBaseColor::Green, CircleBaseSize::Big
        );
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(BodrioMenuLayer::onDemonList));
        btn->setID("demonlist-button"_spr);

        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        }
        return true;
    }

    void onDemonList(CCObject*) {
        DemonListPopup::create()->show();
    }
};
