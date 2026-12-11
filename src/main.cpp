#include <Geode/Geode.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Scrollbar.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>

using namespace geode::prelude;

// Icono de extreme demon
static constexpr auto EXTREME_ICON = "diffIcon_10_btn_001.png";

struct DemonEntry {
    std::string file;      // nombre del archivo en _list.json (sin .json)
    std::string name;
    std::string author;
    std::string verifier;
    int levelID = 0;
    bool ok = false;
};

class DemonListPopup : public Popup {
protected:
    static constexpr float POPUP_W = 400.f;
    static constexpr float POPUP_H = 285.f;
    static constexpr float LIST_W = 340.f;
    static constexpr float LIST_H = 195.f;
    static constexpr float LIST_Y = -20.f;   // desplazamiento vertical de la lista respecto al centro
    static constexpr float ROW_H = 38.f;

    std::vector<DemonEntry> m_entries;
    async::TaskHolder<web::WebResponse> m_listTask;
    std::vector<std::unique_ptr<async::TaskHolder<web::WebResponse>>> m_levelTasks;
    size_t m_pending = 0;
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_subtitle = nullptr;

    std::string baseURL() {
        auto url = Mod::get()->getSettingValue<std::string>("data-url");
        while (!url.empty() && url.back() == '/') url.pop_back();
        return url;
    }

    bool init() {
        if (!Popup::init(POPUP_W, POPUP_H, "GJ_square05.png")) return false;
        this->setTitle("Bodrio Demon List");

        // Iconos de extreme demon a los lados del titulo
        for (float side : {-1.f, 1.f}) {
            auto icon = CCSprite::createWithSpriteFrameName(EXTREME_ICON);
            icon->setScale(.8f);
            m_mainLayer->addChildAtPosition(icon, Anchor::Top, {side * 118.f, -22.f});
        }

        m_subtitle = CCLabelBMFont::create("", "chatFont.fnt");
        m_subtitle->setScale(.7f);
        m_subtitle->setOpacity(180);
        m_mainLayer->addChildAtPosition(m_subtitle, Anchor::Top, {0.f, -42.f});

        m_status = CCLabelBMFont::create("Cargando lista...", "bigFont.fnt");
        m_status->setScale(.5f);
        m_mainLayer->addChildAtPosition(m_status, Anchor::Center, {0.f, LIST_Y});

        this->fetchList();
        return true;
    }

    void fail(std::string const& msg) {
        if (m_status) {
            m_status->setString(msg.c_str());
            m_status->setColor({255, 100, 100});
        }
    }

    // 1) Descarga _list.json (orden = ranking: el primero es el top 1)
    void fetchList() {
        m_listTask.spawn(
            web::WebRequest().get(this->baseURL() + "/_list.json"),
            [this](web::WebResponse res) {
                if (!res.ok()) {
                    return this->fail(fmt::format("Error HTTP {}", res.code()));
                }
                auto json = res.json();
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
            }
        );
    }

    // 2) Descarga el JSON de cada nivel (en paralelo)
    void fetchLevels() {
        m_pending = m_entries.size();
        m_status->setString(fmt::format("Cargando niveles (0/{})...", m_pending).c_str());

        for (size_t i = 0; i < m_entries.size(); i++) {
            auto holder = std::make_unique<async::TaskHolder<web::WebResponse>>();
            holder->spawn(
                web::WebRequest().get(fmt::format("{}/{}.json", this->baseURL(), m_entries[i].file)),
                [this, i](web::WebResponse res) {
                    this->onLevel(i, res);
                }
            );
            m_levelTasks.push_back(std::move(holder));
        }
    }

    void onLevel(size_t i, web::WebResponse& res) {
        auto& en = m_entries[i];
        if (res.ok()) {
            if (auto json = res.json()) {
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

        m_subtitle->setString(fmt::format("{} niveles en el ranking", m_entries.size()).c_str());

        // Fondo de la lista
        auto listBg = CCScale9Sprite::create("square02b_001.png", {0, 0, 80, 80});
        listBg->setContentSize({LIST_W + 10.f, LIST_H + 10.f});
        listBg->setColor({0, 0, 0});
        listBg->setOpacity(110);
        m_mainLayer->addChildAtPosition(listBg, Anchor::Center, {0.f, LIST_Y});

        auto scroll = ScrollLayer::create({LIST_W, LIST_H});
        scroll->m_contentLayer->setLayout(
            ColumnLayout::create()
                ->setAxisReverse(true)
                ->setAxisAlignment(AxisAlignment::End)
                ->setAutoGrowAxis(LIST_H)
                ->setGap(3.f)
        );

        for (size_t i = 0; i < m_entries.size(); i++) {
            scroll->m_contentLayer->addChild(this->makeRow(i + 1, m_entries[i]));
        }
        scroll->m_contentLayer->updateLayout();
        scroll->scrollToTop();

        // Ancla explicita al centro: no depende del valor por defecto de cada version de Geode
        scroll->ignoreAnchorPointForPosition(false);
        scroll->setAnchorPoint({.5f, .5f});
        m_mainLayer->addChildAtPosition(scroll, Anchor::Center, {0.f, LIST_Y});

        m_mainLayer->addChildAtPosition(
            Scrollbar::create(scroll), Anchor::Center, {LIST_W / 2 + 18.f, LIST_Y}
        );
    }

    CCNode* makeRow(size_t rank, DemonEntry const& e) {
        auto row = CCNode::create();
        row->setContentSize({LIST_W, ROW_H});

        // Fondo alternado (oscuro)
        auto bg = CCScale9Sprite::create("square02b_001.png", {0, 0, 80, 80});
        bg->setContentSize(row->getContentSize());
        bg->setAnchorPoint({0, 0});
        bg->setColor(rank % 2 ? ccColor3B{48, 52, 78} : ccColor3B{36, 40, 64});
        bg->setOpacity(230);
        row->addChild(bg);

        // Insignia de rango
        ccColor3B badge = {70, 74, 100};
        if (rank == 1)      badge = {255, 190, 20};
        else if (rank == 2) badge = {200, 205, 215};
        else if (rank == 3) badge = {205, 127, 50};

        auto badgeBg = CCScale9Sprite::create("square02b_001.png", {0, 0, 80, 80});
        badgeBg->setContentSize({40.f, ROW_H - 8.f});
        badgeBg->setColor(badge);
        badgeBg->setPosition({26.f, ROW_H / 2});
        row->addChild(badgeBg);

        auto rankLbl = CCLabelBMFont::create(fmt::format("{}", rank).c_str(), "bigFont.fnt");
        rankLbl->limitLabelWidth(32.f, .65f, .25f);
        rankLbl->setPosition({26.f, ROW_H / 2});
        row->addChild(rankLbl);

        // Nombre
        auto nameLbl = CCLabelBMFont::create(e.name.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({0, .5f});
        nameLbl->setPosition({54.f, ROW_H / 2 + 7.f});
        limitNodeWidth(nameLbl, LIST_W - 54.f - 72.f, .55f, .2f);
        row->addChild(nameLbl);

        if (e.ok) {
            auto infoLbl = CCLabelBMFont::create(
                fmt::format("por {}  |  verif: {}", e.author, e.verifier).c_str(), "chatFont.fnt"
            );
            infoLbl->setAnchorPoint({0, .5f});
            infoLbl->setPosition({54.f, ROW_H / 2 - 9.f});
            limitNodeWidth(infoLbl, LIST_W - 54.f - 72.f, .6f, .3f);
            infoLbl->setOpacity(190);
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
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// Boton en la pantalla de "Buscar niveles", junto a los filtros
class $modify(BodrioSearchLayer, LevelSearchLayer) {
    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;

        auto spr = CircleButtonSprite::createWithSpriteFrameName(
            EXTREME_ICON, .95f, CircleBaseColor::Pink, CircleBaseSize::Medium
        );
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(BodrioSearchLayer::onDemonList));
        btn->setID("demonlist-button"_spr);

        auto filter = this->getChildByIDRecursive("filter-button");
        if (filter && filter->getParent()) {
            auto parent = filter->getParent();
            parent->addChild(btn);
            if (parent->getLayout()) {
                parent->updateLayout();
            } else {
                btn->setPosition(filter->getPosition() - CCPoint{0.f, 40.f});
            }
        } else {
            // Respaldo: menu propio arriba a la derecha
            auto size = CCDirector::get()->getWinSize();
            auto menu = CCMenu::create();
            menu->setPosition({size.width - 30.f, size.height - 60.f});
            menu->addChild(btn);
            btn->setPosition({0, 0});
            this->addChild(menu);
        }
        return true;
    }

    void onDemonList(CCObject*) {
        DemonListPopup::create()->show();
    }
};
