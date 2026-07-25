#include "RemoteControlServer.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Server/HttpServer.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/IWindowService.hpp"

#include <limits>

using Mosaic::NotificationService;
using Mosaic::Server::HttpRequest;
using Mosaic::Server::HttpResponse;

namespace Mosaic
{
    RemoteControlServer::RemoteControlServer(String const& host, RemoteControlOptions const& options)
        : listenHost(host)
        , listenPort(options.port)
        , maxConnections(options.maxConnections)
    {
    }

    RemoteControlServer::~RemoteControlServer()
    {
        stop();
    }

    void RemoteControlServer::setAllowedOrigins(Vector<String> const& origins)
    {
        allowedOrigins = origins;
    }

    bool RemoteControlServer::start()
    {
        if (running)
        {
            return true;
        }

        int const effectiveMaxConnections = (maxConnections <= 0) ? std::numeric_limits<int>::max() : maxConnections;
        httpServer = std::make_unique<Mosaic::Server::HttpServer>(listenHost, listenPort, effectiveMaxConnections, 2);

        httpServer->use([this](HttpRequest& req, HttpResponse& res) -> bool
                        {
                            if (req.method == "OPTIONS")
                            {
                                res.setCors(allowedOrigins);
                                return false;
                            }
                            return true;
                        });

        registerRoutes();

        if (!httpServer->start())
        {
            httpServer.reset();
            return false;
        }
        running = true;
        listenPort = httpServer->getPort();
        startMonitor();

        if (auto* ns = tryGetService<NotificationService>())
        {
            ns->showSuccess(String("Remote control server started at ") + listenHost + ":" + StringUtilities::toString(listenPort));
        }
        return true;
    }

    void RemoteControlServer::stop()
    {
        if (!running)
        {
            return;
        }
        running = false;
        if (httpServer)
        {
            httpServer->stop();
            httpServer.reset();
        }
        stopMonitor();
        hideStatusBar();
        if (auto* ns = tryGetService<NotificationService>())
        {
            ns->showInfo("Remote control server stopped");
        }
    }

    void RemoteControlServer::registerRoutes()
    {
        httpServer->get("/", [this](HttpRequest const& req)
                        {
                            return handleRoot(req);
                        });
        httpServer->get("/health", [this](HttpRequest const& req)
                        {
                            return handleHealth(req);
                        });
        httpServer->post("/handshake", [this](HttpRequest const& req)
                         {
                             return handleHandshake(req);
                         });
        httpServer->post("/heartbeat", [this](HttpRequest const& req)
                         {
                             return handleHeartbeat(req);
                         });
        httpServer->post("/disconnect", [this](HttpRequest const& req)
                         {
                             return handleDisconnect(req);
                         });
        httpServer->post("/api/v1/command", [this](HttpRequest const& req)
                         {
                             return handleCommand(req);
                         });
    }

    HttpResponse RemoteControlServer::cors(HttpResponse response) const
    {
        response.setCors(allowedOrigins);
        return response;
    }

    String RemoteControlServer::extractClientIp(HttpRequest const& request) const
    {
        String xfwd = request.getHeader("X-Forwarded-For");
        if (!xfwd.isEmpty())
        {
            auto comma = xfwd.findFirstOf(',');
            if (comma != String::InvalidIndex)
            {
                return xfwd.substring(0, comma);
            }

            return xfwd;
        }
        String xreal = request.getHeader("X-Real-IP");
        if (!xreal.isEmpty())
        {
            return xreal;
        }
        return request.remoteAddr;
    }

    HttpResponse RemoteControlServer::handleRoot(HttpRequest const& request)
    {
        HttpResponse res;
        (void)request;
        res.statusCode = 200;
        res.contentType = "text/html; charset=utf-8";
        res.body = R"(<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Mosaic Remote Control</title><style>body{font-family:system-ui,Segoe UI,Arial;margin:16px}#pre{margin-bottom:12px}#term{display:none}#log{background:#0a0a0a;color:#d1ffd1;padding:8px;height:260px;overflow:auto;white-space:pre-wrap;border-radius:6px;margin-top:8px;border:1px solid #333}#cmd{width:100%;padding:10px;margin-top:8px;border-radius:6px;border:1px solid #444;outline:none}#actions{margin-top:8px;display:flex;gap:8px}</style></head><body><h1>Mosaic Remote Control</h1><div id="pre"><p>Tap connect to request access.</p><button id="btn">Connect</button><div id="out"></div></div><div id="term"><div id="log"></div><input id="cmd" placeholder="Enter command id and optional args..." autocapitalize="off" autocorrect="off" spellcheck="false"/><div id="actions"><button id="disc">Disconnect</button></div></div><script>const pre=document.getElementById('pre');const term=document.getElementById('term');const out=document.getElementById('out');const log=document.getElementById('log');const cmd=document.getElementById('cmd');const btn=document.getElementById('btn');const disc=document.getElementById('disc');let alive=null;let retryTimer=null;function append(s){log.textContent+=s+'\n';log.scrollTop=log.scrollHeight;}async function startHb(){if(alive) return;alive=setInterval(async()=>{try{const hb=await fetch('/heartbeat',{method:'POST'});if(!hb.ok){append('Heartbeat ['+hb.status+']');clearInterval(alive);alive=null;pre.style.display='';term.style.display='none';}}catch(e){append('Heartbeat error '+e);clearInterval(alive);alive=null;pre.style.display='';term.style.display='none';}},3000);}function proceed(){if(retryTimer){clearTimeout(retryTimer);retryTimer=null;}pre.style.display='none';term.style.display='block';append('Connected. Type a command id, e.g., view.refresh');startHb();cmd.focus();}async function attemptHandshake(){try{const r=await fetch('/handshake',{method:'POST'});out.textContent='Handshake: '+r.status;if(r.ok){proceed();return;}if(r.status===401){retryTimer=setTimeout(attemptHandshake,1000);return;}if(r.status===403){out.textContent='Denied';return;}}catch(e){out.textContent='Error '+e;}retryTimer=setTimeout(attemptHandshake,1000);}btn.onclick=()=>{if(retryTimer){clearTimeout(retryTimer);retryTimer=null;}attemptHandshake();};disc.onclick=async()=>{try{await fetch('/disconnect',{method:'POST'});}catch(e){};if(alive){clearInterval(alive);alive=null;}pre.style.display='';term.style.display='none';};window.addEventListener('beforeunload',()=>{if(retryTimer) clearTimeout(retryTimer);if(alive) clearInterval(alive);});window.addEventListener('load',()=>{attemptHandshake();});cmd.addEventListener('keydown',async(e)=>{if(e.key==='Enter'){const t=cmd.value.trim();if(!t)return;append('> '+t);cmd.value='';const parts=t.split(/\s+/);const id=parts.shift();const args=parts;try{const res=await fetch('/api/v1/command',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id, args})});const txt=await res.text();append('['+res.status+'] '+txt);}catch(err){append('Error '+err);}}});</script></body></html>)";
        return cors(res);
    }

    bool RemoteControlServer::ensureAccepted(String const& clientIp)
    {
        ClientState& st = clients[clientIp];
        if (st.accepted)
        {
            return true;
        }

        if (st.pending)
        {
            return false;
        }
        // If previously denied, treat a new handshake as a fresh request
        st.denied = false;
        st.pending = true;

        if (auto* ns = tryGetService<NotificationService>())
        {
            String title = "Remote control request";
            String message = String("Allow browser at ") + clientIp + String(" to control Mosaic?");
            String id = ns->addNotification(title, message, NotificationType::Warning);
            Vector<NotificationData::NotificationAction> actions;
            actions.append(NotificationData::NotificationAction{
                .id = "allow",
                .label = "Allow",
                .callback = [this, clientIp](String const&)
                {
                    ClientState& s = clients[clientIp];
                    s.accepted = true;
                    s.pending = false;
                    s.denied = false;
                    s.lastHeartbeat = std::chrono::steady_clock::now();
                    activeClient = clientIp;
                },
                .isPrimary = true,
                .dismissOnClick = true,
            });
            actions.append(NotificationData::NotificationAction{
                .id = "deny",
                .label = "Deny",
                .callback = [this, clientIp](String const&)
                {
                    ClientState& s = clients[clientIp];
                    s.accepted = false;
                    s.pending = false;
                    s.denied = true;
                },
                .isPrimary = false,
                .dismissOnClick = true,
            });
            ns->setActions(id, actions);
        }
        return false;
    }

    HttpResponse RemoteControlServer::handleHandshake(HttpRequest const& request)
    {
        HttpResponse res;
        String ip = extractClientIp(request);
        if (!ensureAccepted(ip))
        {
            ClientState const& st = clients[ip];
            if (st.denied)
            {
                res.setError(403, "Denied");
            }
            else
            {
                res.setError(401, "Pending approval");
            }

            return cors(res);
        }
        clients[ip].lastHeartbeat = std::chrono::steady_clock::now();
        showStatusBarConnected(ip);
        res.setJson(R"({"status":"ok"})");
        return cors(res);
    }

    HttpResponse RemoteControlServer::handleHealth(HttpRequest const& request)
    {
        HttpResponse res;
        (void)request;
        res.setJson(R"({"status":"ok"})");
        return cors(res);
    }

    HttpResponse RemoteControlServer::handleHeartbeat(HttpRequest const& request)
    {
        HttpResponse res;
        String ip = extractClientIp(request);
        if (clients.find(ip) == clients.end())
        {
            res.setError(403, "Unknown client");
            return cors(res);
        }

        if (!clients[ip].accepted)
        {
            res.setError(401, "Not accepted");
            return cors(res);
        }

        clients[ip].lastHeartbeat = std::chrono::steady_clock::now();
        showStatusBarConnected(ip);
        res.setJson(R"({"alive":true})");
        return cors(res);
    }

    HttpResponse RemoteControlServer::handleDisconnect(HttpRequest const& request)
    {
        HttpResponse res;
        String ip = extractClientIp(request);
        disconnectClientByUser(ip);
        res.setJson(R"({"disconnected":true})");
        return cors(res);
    }

    HttpResponse RemoteControlServer::handleCommand(HttpRequest const& request)
    {
        HttpResponse res;
        String ip = extractClientIp(request);
        if (clients.find(ip) == clients.end() || !clients[ip].accepted)
        {
            res.setError(401, "Unauthorized");
            return cors(res);
        }

        auto* commandService = tryGetService<CommandService>();
        if (commandService == nullptr)
        {
            res.setError(500, "CommandService not available");
            return cors(res);
        }

        String id;
        Vector<String> args;
        {
            std::string body = std::string(request.body);
            auto idKey = body.find("\"id\"");
            if (idKey != std::string::npos)
            {
                auto colon = body.find(':', idKey);
                auto q1 = body.find('"', colon + 1);
                auto q2 = body.find('"', q1 + 1);
                if (q1 != std::string::npos && q2 != std::string::npos && q2 > q1)
                {
                    id = body.substr(q1 + 1, q2 - q1 - 1);
                }
            }
            auto argsKey = body.find("\"args\"");
            if (argsKey != std::string::npos)
            {
                auto lb = body.find('[', argsKey);
                auto rb = body.find(']', lb + 1);
                if (lb != std::string::npos && rb != std::string::npos && rb > lb)
                {
                    std::string inner = body.substr(lb + 1, rb - lb - 1);
                    size_t pos = 0;
                    while (true)
                    {
                        auto s = inner.find('"', pos);
                        if (s == std::string::npos)
                        {
                            break;
                        }
                        auto e = inner.find('"', s + 1);
                        if (e == std::string::npos)
                        {
                            break;
                        }
                        args.append(String(inner.substr(s + 1, e - s - 1)));
                        pos = e + 1;
                    }
                }
            }
        }

        // Trim id and args
        StringUtilities::trim(id);
        for (auto& a : args)
        {
            StringUtilities::trim(a);
        }

        if (id.isEmpty())
        {
            res.setError(400, "Missing id");
            return cors(res);
        }

        bool ok = args.isEmpty() ? commandService->executeCommand(id)
                                 : commandService->executeCommand(id, args);
        if (ok)
        {
            res.setJson(String("{\"ok\":true,\"id\":\"") + id + "\"}");
        }
        else
        {
            res.setError(400, String("Failed to execute: ") + id);
        }
        return cors(res);
    }

    void RemoteControlServer::startMonitor()
    {
        monitorRunning.store(true);
        monitorThread = std::thread([this]()
                                    {
                                        while (monitorRunning.load())
                                        {
                                            auto now = std::chrono::steady_clock::now();
                                            for (auto& [ip, st] : clients)
                                            {
                                                if (!st.accepted)
                                                {
                                                    continue;
                                                }
                                                auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - st.lastHeartbeat).count();
                                                if (elapsed > 10)
                                                {
                                                    st.accepted = false;
                                                    hideStatusBar();
                                                    if (auto* ns = tryGetService<NotificationService>())
                                                    {
                                                        ns->showWarning(String("Remote control client disconnected: ") + ip);
                                                    }
                                                }
                                            }
                                            std::this_thread::sleep_for(std::chrono::seconds(1));
                                        }
                                    });
    }

    void RemoteControlServer::showStatusBarConnected(String const& clientIp)
    {
        auto* ws = tryGetService<Mosaic::UI::IWindowService>();
        if (ws == nullptr)
        {
            return;
        }

        if (statusBarItem == nullptr)
        {
            statusBarItem = ws->createStatusBarItem("remote.client", Mosaic::UI::StatusBarAlignment::Left, 100);
            statusBarItem->setTooltip("Remote client connected");
            statusBarItem->setCommand([this]()
                                      {
                                          disconnectClientByUser(activeClient);
                                      });
        }
        String label = String("$(link-external) Remote ") + clientIp;
        statusBarItem->setText(label);
        statusBarItem->show();
    }

    void RemoteControlServer::hideStatusBar()
    {
        if (statusBarItem != nullptr)
        {
            statusBarItem->hide();
        }
    }

    void RemoteControlServer::disconnectClientByUser()
    {
        disconnectClientByUser(activeClient);
        hideStatusBar();
        if (auto* ns = tryGetService<NotificationService>())
        {
            ns->showInfo("Remote client disconnected by user");
        }
    }

    void RemoteControlServer::disconnectClientByUser(String const& clientIp)
    {
        auto it = clients.find(clientIp);
        if (it != clients.end())
        {
            it->second.accepted = false;
            it->second.pending = false;
            it->second.denied = false;
        }

        if (activeClient == clientIp)
        {
            activeClient = "";
        }
        hideStatusBar();
    }

    void RemoteControlServer::stopMonitor()
    {
        monitorRunning.store(false);
        if (monitorThread.joinable())
        {
            monitorThread.join();
        }
    }
}
