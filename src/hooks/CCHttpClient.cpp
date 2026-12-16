#include <Geode/modify/CCHttpClient.hpp>
#include <string_view>
#include "../ServerAPI.hpp"

using namespace geode::prelude;

class $modify(CCHttpClient) {
	void send(CCHttpRequest* req)
    {
        std::string url = req->getUrl();
        const auto& baseUrl = ServerAPI::get()->getBaseUrl();
        const auto& secondaryUrl = ServerAPI::get()->getSecondaryUrl();
        auto newUrl = ServerAPI::get()->getCurrentURL();

        if (newUrl == "NONE_REGISTERED") {
            return CCHttpClient::send(req);
        }
        constexpr std::string_view newgroundsPrefix = "https://www.newgrounds.com/audio/download/";
        if (url.starts_with(newgroundsPrefix)
            && !Mod::get()->getSettingValue<bool>("audio-fix")
        ) {
            req->setUrl(url.replace(0, newgroundsPrefix.size(), newUrl + "music/").c_str());
            return CCHttpClient::send(req);
        }
        if (url.starts_with(baseUrl)) {
            req->setUrl(url.replace(0, baseUrl.length(), newUrl).c_str());
        } else if (url.starts_with(secondaryUrl)) {
            req->setUrl(url.replace(0, secondaryUrl.length(), newUrl).c_str());
        }
        CCHttpClient::send(req);
    }
};
