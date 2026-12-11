#include "HubManager.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>

using namespace geode::prelude;

namespace {
    std::string str(matjson::Value const& v, char const* key) {
        return v[key].asString().unwrapOr("");
    }

    std::string lower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
        return s;
    }
}

HubManager* HubManager::get() {
    static HubManager instance;
    return &instance;
}

Result<> HubManager::parseIndex(matjson::Value const& json) {
    auto arr = json["mods"].asArray();
    if (!arr) {
        return Err("El índice no tiene una lista \"mods\"");
    }

    std::vector<HubMod> out;
    for (auto const& item : arr.unwrap()) {
        HubMod m;
        m.id = str(item, "id");
        m.name = str(item, "name");
        m.developer = str(item, "developer");
        m.description = str(item, "description");
        m.version = str(item, "version");
        m.download = str(item, "download");
        m.sha256 = lower(str(item, "sha256"));
        m.repo = str(item, "repo");

        // Entradas inválidas se ignoran
        if (m.id.empty() || m.version.empty() || m.download.empty()) continue;
        if (m.name.empty()) m.name = m.id;
        out.push_back(std::move(m));
    }

    m_mods = std::move(out);
    m_loaded = true;
    return Ok();
}

void HubManager::fetchIndex(Callback cb) {
    auto url = Mod::get()->getSettingValue<std::string>("index-url");
    if (!url.starts_with("https://")) {
        cb(Err("La URL del índice debe empezar por https://"));
        return;
    }

    m_indexListener.bind([this, cb](web::WebTask::Event* e) {
        auto* res = e->getValue();
        if (!res) return;  // progreso / cancelado

        if (!res->ok()) {
            cb(Err("No se pudo descargar el índice (HTTP {})", res->code()));
            return;
        }
        auto json = res->json();
        if (!json) {
            cb(Err("El índice no es un JSON válido"));
            return;
        }
        cb(this->parseIndex(json.unwrap()));
    });

    auto req = web::WebRequest();
    req.userAgent("GeodeModLauncher/1.0");
    req.followRedirects(true);
    m_indexListener.setFilter(req.get(url));
}

HubState HubManager::stateOf(HubMod const& mod) const {
    if (m_busy.contains(mod.id)) return HubState::Busy;
    if (m_pending.contains(mod.id)) return HubState::PendingRestart;

    auto* installed = Loader::get()->getInstalledMod(mod.id);
    if (!installed) return HubState::NotInstalled;

    auto remote = VersionInfo::parse(mod.version);
    if (remote && remote.unwrap() > installed->getVersion()) {
        return HubState::UpdateAvailable;
    }
    return HubState::Installed;
}

size_t HubManager::updatesAvailable() const {
    size_t n = 0;
    for (auto const& m : m_mods) {
        if (this->stateOf(m) == HubState::UpdateAvailable) n++;
    }
    return n;
}

void HubManager::install(HubMod const& mod, Callback cb) {
    if (m_busy.contains(mod.id)) return;

    // Solo https, para no descargar código por canales inseguros
    if (!mod.download.starts_with("https://")) {
        cb(Err("URL de descarga no válida"));
        return;
    }

    auto dir = Mod::get()->getSaveDir() / "downloads";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    auto tmp = dir / (mod.id + ".geode.part");

    m_busy.insert(mod.id);

    auto listener = std::make_unique<EventListener<web::WebTask>>();
    listener->bind([this, mod, tmp, cb](web::WebTask::Event* e) {
        auto* res = e->getValue();
        if (!res) return;

        auto result = this->finishInstall(mod, tmp, *res);
        m_busy.erase(mod.id);
        if (result) m_pending.insert(mod.id);
        cb(std::move(result));
    });

    auto req = web::WebRequest();
    req.userAgent("GeodeModLauncher/1.0");
    req.followRedirects(true);
    listener->setFilter(req.get(mod.download));
    m_downloads[mod.id] = std::move(listener);
}

Result<> HubManager::finishInstall(HubMod const& mod, std::filesystem::path const& tmp, web::WebResponse& res) {
    if (!res.ok()) {
        return Err("Error de descarga (HTTP {})", res.code());
    }
    if (auto w = res.into(tmp); !w) {
        return Err("No se pudo guardar el archivo: {}", w.unwrapErr());
    }

    std::error_code ec;

    // Verificación de integridad (si el índice trae sha256)
    if (!mod.sha256.empty()) {
        auto bytes = utils::file::readBinary(tmp);
        if (!bytes) {
            std::filesystem::remove(tmp, ec);
            return Err("No se pudo leer el archivo descargado");
        }
        if (lower(utils::hash::sha256(bytes.unwrap())) != mod.sha256) {
            std::filesystem::remove(tmp, ec);
            return Err("El hash SHA-256 no coincide, descarga descartada");
        }
    }

    // Si ya está instalado, se reemplaza su .geode; si no, <id>.geode en la carpeta de mods
    std::filesystem::path dest = dirs::getModsDir() / (mod.id + ".geode");
    if (auto* installed = Loader::get()->getInstalledMod(mod.id)) {
        dest = installed->getPackagePath();
    }

    std::filesystem::rename(tmp, dest, ec);
    if (ec) {
        ec.clear();
        std::filesystem::copy_file(tmp, dest, std::filesystem::copy_options::overwrite_existing, ec);
        std::error_code ignored;
        std::filesystem::remove(tmp, ignored);
        if (ec) {
            return Err("No se pudo copiar a la carpeta de mods: {}", ec.message());
        }
    }
    return Ok();
}
