#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

// Una entrada del index.json del repositorio hub.
struct HubMod {
    std::string id;
    std::string name;
    std::string developer;
    std::string description;
    std::string version;
    std::string download;  // URL https del .geode
    std::string sha256;    // opcional, hex en minúsculas
    std::string repo;      // opcional, "owner/repo"
};

enum class HubState {
    NotInstalled,
    Installed,
    UpdateAvailable,
    PendingRestart,
    Busy,
};

class HubManager {
public:
    using Callback = std::function<void(geode::Result<>)>;

    static HubManager* get();

    // Descarga y parsea el índice. El callback se ejecuta en el hilo principal.
    void fetchIndex(Callback cb);

    // Descarga el .geode, verifica el hash y lo deja en la carpeta de mods.
    void install(HubMod const& mod, Callback cb);

    std::vector<HubMod> const& mods() const { return m_mods; }
    HubState stateOf(HubMod const& mod) const;
    size_t updatesAvailable() const;
    size_t pendingRestart() const { return m_pending.size(); }
    bool indexLoaded() const { return m_loaded; }

private:
    geode::Result<> finishInstall(HubMod const& mod, std::filesystem::path const& tmp, geode::utils::web::WebResponse& res);
    geode::Result<> parseIndex(matjson::Value const& json);

    std::vector<HubMod> m_mods;
    std::set<std::string> m_pending;
    std::set<std::string> m_busy;
    bool m_loaded = false;

    geode::EventListener<geode::utils::web::WebTask> m_indexListener;
    std::map<std::string, std::unique_ptr<geode::EventListener<geode::utils::web::WebTask>>> m_downloads;
};
