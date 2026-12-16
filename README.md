# Server API
API to communicate with servers, allowing public and private server support. Also allows GDPS developers to use URLs longer than 35 characters!

## Credits
- [GD Noxi](https://www.youtube.com/channel/UCdZjMv0DCgkFQz_lklsYYJw): Fix for NCS Music
- [M41den](https://github.com/m41denx): Fix for extra /
- [Dank](https://github.com/dankmeme01) and [Cvolton](https://github.com/cvolton): Help fixing support for GD from the Amazon App Store

## Usage (Developer)
This version targets Geode 6.0.0 or later in the 6.x series and Geometry Dash 2.2091. Use `<wunexomeow.server_api/ServerAPIEvents.hpp>` when declaring Server API as a dependency. If you bundle the header for optional use, replace your copy with the [Geode 6 header](include/ServerAPIEvents.hpp) and rebuild your mod.

Server API matches the built-in HTTP and HTTPS `www.boomlings.com/database/` prefixes. Game binaries patched to use a different default host are not automatically detected.

Servers are returned as a struct with 3 values: url, prio, and id.<br/>

- `server.url` is the actual server url
- `server.priority` is the server priority. The server registered with the highest priority will be the one GD connects to for online interactions.
- `server.id` is a handle to your server used to interact with Server API.<br/>

### Getting the server currently in use
To get the currently used server, use `ServerAPIEvents::getCurrentServer()`. Whatever server has the highest priority is returned.<br/>
Example of getting something from the servers, uses Geode's web api
```c++
#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

#include <wunexomeow.server_api/ServerAPIEvents.hpp>
// or, if you dont want to require dep and have the header in your source
#include "ServerAPIEvents.hpp"

using namespace geode::prelude;

class $modify(MenuLayer) {
    struct Fields {
        async::TaskHolder<web::WebResponse> m_request;
    };

    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }

        auto baseUrl = ServerAPIEvents::getCurrentServer().url;
        if (baseUrl.empty() || baseUrl == "NONE_REGISTERED") {
            return true;
        }
        auto req = web::WebRequest();
        req.bodyString(fmt::format("secret=Wmfd2893gb7&targetAccountID={}", GJAccountManager::get()->m_accountID));
        req.userAgent("");
        m_fields->m_request.spawn(req.post(baseUrl + "getGJUserInfo20.php"), [](web::WebResponse response) {
            log::info("{}", response.string().unwrapOr("Request failed."));
        });
        return true;
    }
};
```
### Registering a server
Call `ServerAPIEvents::registerServer(url, priority)` to register a server. It returns a `Server` struct. Store its `id` if you plan to edit or remove the registration.
Here's an example.
```c++
#include <wunexomeow.server_api/ServerAPIEvents.hpp>
// or, if you dont want to require dep and have the header in your source
#include "ServerAPIEvents.hpp"

class ExampleClass {
    private:
        // Storing the server for later usage. Changing values here ***does not*** update values in Server API unles you use updateServer (documented below)
        ServerAPIEvents::Server server;
    public: 
        void init()
        {
            // This server will be used if all other servers have a priority less than 10.
            this->server = ServerAPIEvents::registerServer("https://my-epic-gd-servers.google.com", 10);
        }
};
```
### Editing a server
To edit a server, use `ServerAPIEvents::updateServer` with parameters based on what you're updating. The ID in these is the one given in server structs.
- `ServerAPIEvents::updateServer(id, url)` - This just updates the URL.
- `ServerAPIEvents::updateServer(id, priority)` - This just updates the priority. 
- `ServerAPIEvents::updateServer(id, url, priority)` - This updates the URL and priority.
- `ServerAPIEvents::updateServer(server)` - This updates the URL and priority, although using a Server struct.
```c++
#include <wunexomeow.server_api/ServerAPIEvents.hpp>
// or, if you dont want to require dep and have the header in your source
#include "ServerAPIEvents.hpp"

class ExampleClass {
    private:
        ServerAPIEvents::Server server;
    public: 
        void myFunc()
        {
            // Updating just the URL
            ServerAPIEvents::updateServer(this->server.id, "https://my-other-epic-servers.bing.com");
            // Updating just the priority
            ServerAPIEvents::updateServer(this->server.id, 6);
            // Updating the URL and priority
            ServerAPIEvents::updateServer(this->server.id, "https://my-other-epic-gd-servers.bing.com", 10);
            // Updating the URL and priority with a server struct
            ServerAPIEvents::updateServer({
                .id = this->server.id,
                .url = "https://my-other-epic-gd-servers.bing.com",
                .priority = 6,
            });
        }
};
```
### Getting info from an ID
You can get the URL with `ServerAPI::get()->getURLById(id);`. If there isn't a URL with that id, it'll return an empty string.<br>
You can get the URL with `ServerAPI::get()->getPrioById(id);`. If there isn't a URL with that id, it'll return zero.
```c++
void myFunc()
{
    // Getting the URL.
    // If there isn't a url with this id, it'll return ""
    auto url = ServerAPIEvents::getServerById(1).url;
    // If there isn't a server with this id, it'll return 0
    auto prio = ServerAPIEvents::getServerById(1).priority;
}
```
### Removing a server
If you're done with the server and want to remove it, use `ServerAPIEvents::removeServer(id)`.
```c++
#include <wunexomeow.server_api/ServerAPIEvents.hpp>
// or, if you dont want to require dep and have the header in your source
#include "ServerAPIEvents.hpp"

class ExampleClass {
    private:
        ServerAPIEvents::Server server;
    public: 
        void myFunc()
        {
            ServerAPIEvents::removeServer(this->server.id);
        }
};
```
### Getting all servers
To list the registered servers, use `ServerAPIEvents::getRegisteredServers()`.<br/>
This returns a `std::map<int, std::pair<std::string, int>>` which contains server registry data as (ID/Handle, (URL, Priority))
```c++
#include <wunexomeow.server_api/ServerAPIEvents.hpp>
// or, if you dont want to require dep and have the header in your source
#include "ServerAPIEvents.hpp"

class ExampleClass {
    public: 
        void myFunc()
        {
            // <id/handle, <url, priority>>
            std::map<int, std::pair<std::string, int>> servers = ServerAPIEvents::getRegisteredServers();
            
            // do something with the servers
        }
};
```
### Dealing with unexpected server changes
Some other mods may add a server and cause the server the game is using to switch unexpectedly. If that mod doesn't clean up after itself, bugs may occur.
To remedy this, listen for a `ServerUpdatingEvent`, it contains info on who changed the server and what server is being switched to, you may use this to see if you need
to do any protective measures.
```c++
class MyModsManager {
    bool m_shouldSaveGameData;
public:
    void shouldSaveGameData(bool should) {
        m_shouldSaveGameData = should;
    }
};

$on_mod(Loaded) {
    ServerUpdatingEvent().listen([](const Mod* updater, const std::string&) {
        bool trusted = updater && updater->getID() == "devitrust.mod-i-trust";
        MyModsManager::get()->shouldSaveGameData(trusted);
        return ListenerResult::Propagate;
    }).leak();
}
```
## Contributing
This project is open source so feedback and controbutions are always welcome!
### Reporting bugs
Simply open an issue in the issues tab of the repository, describe the bug to the best of your ability, and we can take a crack at it!
### Contributing code
If you'd like to fix any bugs, add new features, or otherwise improve the project in any way, simply create a pull request! Help is always appreciated! Please take care not to make any changes that break existing code for users. This project doesn't have the best codebase in the world and could be made a lot better if it were rewritten from the ground up, but it will not be any time soon.
