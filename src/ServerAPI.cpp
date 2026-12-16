#define GEODE_DEFINE_EVENT_EXPORTS
#include <algorithm>
#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include "ServerAPI.hpp"
#include "VoidCast.hpp"

using namespace ServerAPIEvents;
using namespace geode::prelude;

const StringMap<ServerAPITrust::TrustLevel> ServerAPI::m_trustedModsLUT = {
    {"lblazen.gdps_hub", ServerAPITrust::TrustLevel::HighlyTrusted},
    {"wunexomeow.gdps-switcher", ServerAPITrust::TrustLevel::HighlyTrusted}
};

ServerAPI* ServerAPI::instance = nullptr;

int ServerAPI::registerURL(std::string url, int priority) {
    if (!url.ends_with("/")) url += "/";
    // <id, <url, prio>>
    this->m_overrides[this->m_nextId] = std::pair(std::move(url), priority);
    this->m_nextId++;
    evaluateCache();
    return this->m_nextId - 1;
}

void ServerAPI::updateURLAndPrio(int id, std::string url, int priority) {
    if (!m_overrides.contains(id)) {
        log::error("Attempted to update priority of server ({}) which does not exist", id);
        return;
    }
    if (!url.ends_with("/")) url = url + "/";
    this->m_overrides[id] = std::pair(std::move(url), priority);
    evaluateCache();
}

void ServerAPI::updateURL(int id, std::string url) {
    if (!m_overrides.contains(id)) {
        log::error("Attempted to update priority of server ({}) which does not exist", id);
        return;
    }
    if (!url.ends_with("/")) url = url + "/";
    m_overrides[id].first = std::move(url);
    evaluateCache(); // TODO: Maybe cache should use references to the servers?
}

void ServerAPI::updatePrio(int id, int priority) {
    if (!m_overrides.contains(id)) {
        log::error("Attempted to update priority of server ({}) which does not exist", id);
        return;
    }
    m_overrides[id].second = priority;
    evaluateCache();
}

std::string ServerAPI::getURLById(int id) {
    for (const auto& [uid, urlPrio] : m_overrides) {
        if (id == uid) {
            return urlPrio.first;
        }
    }
    return "";
}

int ServerAPI::getPrioById(int id) {
    for (const auto& [uid, urlPrio] : m_overrides) {
        if (id == uid) {
            return urlPrio.second;
        }
    }
    return 0;
}

std::string ServerAPI::getCurrentURL() {
    return m_cache.URL;
}

int ServerAPI::getCurrentPrio() {
    return m_cache.Priority;
}

int ServerAPI::getCurrentId() {
    return m_cache.ID;
}

const StringMap<ServerAPITrust::TrustLevel>& ServerAPI::getTrustedMods() {
    return m_trustedModsLUT;
}

void ServerAPI::removeURL(int id) {
    this->m_overrides.erase(id);
    if (m_overrides.empty()) {
        m_cache = ServerCache::none();
    }
}

std::map<int, std::pair<std::string, int>> ServerAPI::getAllServers() {
    return m_overrides;
}

std::string ServerAPI::getBaseUrl() {
    return "https://www.boomlings.com/database/";
}

std::string ServerAPI::getSecondaryUrl() {
    return "http://www.boomlings.com/database/";
}

void ServerAPI::init() {
    m_cache = ServerCache::none();

    // Overrides web requests to base servers from other mods (Requires them to have a cookie __SERVERAPI_OVERRIDE_URL=1)
    m_webRequestInterceptor = web::WebRequestInterceptEvent().listen([this](std::string_view, web::WebRequest& req) -> ListenerResult {
        const auto& headers = req.getHeaders();
        const auto cookies = headers.find("Cookie");
        if (cookies == headers.end() ||
            std::ranges::find(cookies->second, "__SERVERAPI_OVERRIDE_URL=1") == cookies->second.end()) {
            return ListenerResult::Propagate;
        }

        const auto newUrl = getCurrentURL();
        if (newUrl == "NONE_REGISTERED") {
            return ListenerResult::Propagate;
        }

        std::string url(req.getUrl());
        for (const auto& prefix : {getBaseUrl(), getSecondaryUrl()}) {
            if (url.starts_with(prefix)) {
                url.replace(0, prefix.size(), newUrl);
                req.url(std::move(url));
                break;
            }
        }

        return ListenerResult::Propagate;
    });
}

void ServerAPI::evaluateCache() {
    std::pair<std::string, int> highestServer = std::make_pair("NONE_REGISTERED", INT_MIN);
    int highestServerId = 0;
    
    for (const auto& [id, server] : m_overrides) {
        const auto& [url, prio] = server;
        if (prio > highestServer.second) {
            highestServerId = id;
            highestServer = server;
        }
    }

    m_cache.ID = highestServerId;
    m_cache.URL = highestServer.first;
    m_cache.Priority = highestServer.second;
}

ServerAPI* ServerAPI::get() {
    if (!instance) {
        instance = new ServerAPI();
        instance->init();
    }
    return instance;
};

template <typename CFunc, typename... TArgs>
requires std::invocable<CFunc, ServerAPI*, TArgs...> // Must be method of ServerAPI
decltype(auto) ServerAPI::doAndNotifyIfServerUpdate(CFunc&& func, Mod* updater, TArgs&&... args) {
    int oldID = m_cache.ID;

    // Void is an incomplete type, so we have to hack our way around it
    using TRet = VoidCastT<std::invoke_result_t<CFunc, ServerAPI*, TArgs...>>;
    using TCastBack = std::invoke_result_t<CFunc, ServerAPI*, TArgs...>;
    TRet ret = safeInvoke(
        std::forward<CFunc>(func),
        this,
        std::forward<TArgs>(args)...
    );

    // Server has updated
    if (oldID != m_cache.ID) {
        ServerUpdatingEvent().send(updater, m_cache.URL);
    }

    // Cast back to void if original result type is void
    return static_cast<TCastBack>(ret);
}

Server ServerAPIEvents::getCurrentServer() {
    return {
        .id = ServerAPI::get()->getCurrentId(),
        .url = ServerAPI::get()->getCurrentURL(),
        .priority = ServerAPI::get()->getCurrentPrio()
    };
}

Server ServerAPIEvents::getServerById(int id) {
    return {
        .id = id,
        .url = ServerAPI::get()->getURLById(id),
        .priority = ServerAPI::get()->getPrioById(id)
    };
}

Server ServerAPIEvents::registerServer(std::string url, int priority, Mod* sender) {
    int id = ServerAPI::get()->doAndNotifyIfServerUpdate(&ServerAPI::registerURL, sender, url, priority);
    return {
        .id = id,
        .url = std::move(url),
        .priority = priority
    };
}

void ServerAPIEvents::updateServer(int id, std::string url, int priority, Mod* sender) {
    if (url != "") {
        if (priority != 0) {
            ServerAPI::get()->doAndNotifyIfServerUpdate(&ServerAPI::updateURLAndPrio, sender, id, std::move(url), priority);
        } else {
            ServerAPI::get()->doAndNotifyIfServerUpdate(&ServerAPI::updateURL, sender, id, std::move(url));
        }
    } else {
        ServerAPI::get()->doAndNotifyIfServerUpdate(&ServerAPI::updatePrio, sender, id, priority);
    }
}

void ServerAPIEvents::removeServer(int id, Mod* sender) {
    ServerAPI::get()->doAndNotifyIfServerUpdate(&ServerAPI::removeURL, sender, id);
}

std::string ServerAPIEvents::getBaseUrl() {
    return ServerAPI::get()->getBaseUrl();
}

std::string ServerAPIEvents::getSecondaryUrl() {
    return ServerAPI::get()->getSecondaryUrl();
}

std::map<int, std::pair<std::string, int>> ServerAPIEvents::getRegisteredServers() {
    return ServerAPI::get()->getAllServers();
}

StringMap<ServerAPITrust::TrustLevel> ServerAPITrust::getTrustedMods() {
    return ServerAPI::get()->getTrustedMods();
}
