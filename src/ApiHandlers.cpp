#include "routeadviser/ApiHandlers.hpp"
#include "routeadviser/DataLoader.hpp"

#include <utility>
#include <vector>

namespace routeadviser {

using json = nlohmann::json;

namespace {

void sendJson(httplib::Response& res, int status, const json& body) {
    res.status = status;
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    res.set_content(body.dump(), "application/json; charset=utf-8");
}

bool parseJsonBody(const httplib::Request& req, json& out, httplib::Response& res) {
    try {
        out = req.body.empty() ? json::object() : json::parse(req.body);
        return true;
    } catch (const std::exception& e) {
        sendJson(res, 400, {{"ok", false}, {"error", std::string("Invalid JSON body: ") + e.what()}});
        return false;
    }
}

} // namespace

RouteAdviserApp::RouteAdviserApp(std::string dataFilePath)
    : dataFilePath_(std::move(dataFilePath)) {}

bool RouteAdviserApp::init(std::string& outError) {
    std::lock_guard<std::mutex> lock(mutex_);
    return DataLoader::loadFromFile(dataFilePath_, graph_, outError);
}

json RouteAdviserApp::locationToJson(const CampusLocation& loc) {
    return json{
        {"id", loc.id},
        {"name", loc.name},
        {"type", toString(loc.type)},
        {"rampAvailable", toString(loc.rampAvailable)},
        {"stairsAvailable", toString(loc.stairsAvailable)},
        {"liftAvailable", toString(loc.liftAvailable)},
        {"dataSource", loc.dataSource},
        {"verified", loc.verified},
        {"description", loc.description},
        {"layoutX", loc.layoutX},
        {"layoutY", loc.layoutY}
    };
}

json RouteAdviserApp::pathToJson(const CampusPath& path) {
    return json{
        {"id", path.id},
        {"from", path.from},
        {"to", path.to},
        {"distanceMeters", path.distanceMeters},
        {"isClosed", path.isClosed},
        {"stepFree", toString(path.stepFree)}
    };
}

json RouteAdviserApp::routeToJson(const Route& route) {
    json pathsJson = json::array();
    for (const auto& p : route.orderedPaths) {
        pathsJson.push_back(pathToJson(p));
    }
    return json{
        {"found", route.isFound()},
        {"status", toString(route.status)},
        {"policyUsed", toString(route.policyUsed)},
        {"orderedLocationIds", route.orderedLocationIds},
        {"orderedPaths", pathsJson},
        {"totalDistanceMeters", route.totalDistanceMeters},
        {"segmentCount", route.segmentCount()},
        {"stepFreeConfidence", route.isFound() ? json(toString(route.stepFreeConfidence)) : json(nullptr)},
        {"explanation", route.explanation}
    };
}

json RouteAdviserApp::connectivityToJson(const CampusGraph& graph) {
    auto conn = graph.computeConnectivity();
    json locComp = json::object();
    const auto& locs = graph.allLocations();
    for (std::size_t i = 0; i < locs.size(); ++i) {
        locComp[locs[i].id] = conn.locationComponent[i];
    }
    return json{
        {"componentCount", conn.componentCount},
        {"groups", conn.groups},
        {"locationComponent", locComp}
    };
}

json RouteAdviserApp::undoStackToJson(const CampusGraph& graph) {
    json arr = json::array();
    for (const auto& act : graph.undoStack().snapshot()) {
        arr.push_back({
            {"pathId", act.pathId},
            {"previousClosed", act.previousClosed},
            {"newClosed", act.newClosed}
        });
    }
    return arr;
}

void RouteAdviserApp::registerRoutes(httplib::Server& server) {
    // Preflight CORS support
    server.Options(R"(/api/.*)", [](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.status = 204;
    });

    server.Get("/api/health", [this](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mutex_);
        sendJson(res, 200, {
            {"status", "ok"},
            {"locations", graph_.locationCount()},
            {"paths", graph_.pathCount()},
            {"undoCount", graph_.undoStack().size()}
        });
    });

    server.Get("/api/campus", [this](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mutex_);
        json locs = json::array();
        for (const auto& l : graph_.allLocations()) {
            locs.push_back(locationToJson(l));
        }
        json paths = json::array();
        for (const auto& p : graph_.allPaths()) {
            paths.push_back(pathToJson(p));
        }
        const auto& meta = graph_.metadata();
        sendJson(res, 200, {
            {"metadata", {
                {"schemaVersion", meta.schemaVersion},
                {"description", meta.description},
                {"disclaimer", meta.disclaimer}
            }},
            {"locations", locs},
            {"paths", paths},
            {"connectivity", connectivityToJson(graph_)},
            {"undoCount", graph_.undoStack().size()},
            {"undoStack", undoStackToJson(graph_)}
        });
    });

    server.Post("/api/route", [this](const httplib::Request& req, httplib::Response& res) {
        json body;
        if (!parseJsonBody(req, body, res)) return;

        std::string startId = body.value("startId", "");
        std::string destId = body.value("destId", "");
        StepFreePolicy policy = parseStepFreePolicy(body.value("policy", "AVOID_KNOWN_NO"));

        std::lock_guard<std::mutex> lock(mutex_);
        RouteFinder finder(graph_);
        RouteComparison comp = finder.compareRoutes(startId, destId, policy);

        sendJson(res, 200, {
            {"shortest", routeToJson(comp.shortest)},
            {"accessible", routeToJson(comp.accessible)},
            {"fewestStops", routeToJson(comp.fewestStops)},
            {"identicalShortestAndAccessible", comp.identicalShortestAndAccessible},
            {"extraMeters", comp.extraMeters},
            {"extraMinutes", comp.extraMinutes},
            {"advisory", comp.advisory}
        });
    });

    server.Get("/api/search", [this](const httplib::Request& req, httplib::Response& res) {
        std::string q = req.has_param("q") ? req.get_param_value("q") : "";
        std::lock_guard<std::mutex> lock(mutex_);
        auto matches = graph_.searchLocations(q);
        json arr = json::array();
        for (const auto& loc : matches) {
            arr.push_back(locationToJson(loc));
        }
        sendJson(res, 200, {
            {"query", q},
            {"count", arr.size()},
            {"results", arr}
        });
    });

    server.Post("/api/paths/toggle", [this](const httplib::Request& req, httplib::Response& res) {
        json body;
        if (!parseJsonBody(req, body, res)) return;

        std::string pathId = body.value("pathId", "");
        if (pathId.empty()) {
            sendJson(res, 400, {{"ok", false}, {"error", "pathId is required"}});
            return;
        }

        std::lock_guard<std::mutex> lock(mutex_);
        bool ok = false;
        if (body.contains("isClosed") && body["isClosed"].is_boolean()) {
            ok = graph_.setPathClosed(pathId, body["isClosed"].get<bool>());
        } else {
            ok = graph_.togglePathClosed(pathId);
        }

        if (!ok) {
            sendJson(res, 404, {{"ok", false}, {"error", "Unknown pathId: " + pathId}});
            return;
        }

        const CampusPath* updated = graph_.getPath(pathId);
        sendJson(res, 200, {
            {"ok", true},
            {"path", pathToJson(*updated)},
            {"undoCount", graph_.undoStack().size()},
            {"undoStack", undoStackToJson(graph_)},
            {"connectivity", connectivityToJson(graph_)}
        });
    });

    server.Post("/api/paths/undo", [this](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mutex_);
        PathToggleAction restored;
        if (!graph_.undoLastPathAction(&restored)) {
            sendJson(res, 400, {
                {"ok", false},
                {"error", "Nothing to undo"},
                {"undoCount", 0},
                {"undoStack", json::array()}
            });
            return;
        }
        const CampusPath* updated = graph_.getPath(restored.pathId);
        sendJson(res, 200, {
            {"ok", true},
            {"restored", {
                {"pathId", restored.pathId},
                {"previousClosed", restored.previousClosed},
                {"newClosed", restored.newClosed}
            }},
            {"path", updated ? pathToJson(*updated) : json(nullptr)},
            {"undoCount", graph_.undoStack().size()},
            {"undoStack", undoStackToJson(graph_)},
            {"connectivity", connectivityToJson(graph_)}
        });
    });

    server.Post("/api/paths/reset", [this](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mutex_);
        std::string err;
        if (!DataLoader::loadFromFile(dataFilePath_, graph_, err)) {
            sendJson(res, 500, {{"ok", false}, {"error", err}});
            return;
        }
        sendJson(res, 200, {
            {"ok", true},
            {"undoCount", 0},
            {"undoStack", json::array()},
            {"connectivity", connectivityToJson(graph_)}
        });
    });

    server.Get("/api/connectivity", [this](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mutex_);
        sendJson(res, 200, connectivityToJson(graph_));
    });

    server.Post("/api/visualize/dijkstra", [this](const httplib::Request& req, httplib::Response& res) {
        json body;
        if (!parseJsonBody(req, body, res)) return;

        std::string startId = body.value("startId", "");
        std::string destId = body.value("destId", "");
        StepFreePolicy policy = parseStepFreePolicy(body.value("policy", "NONE"));

        std::lock_guard<std::mutex> lock(mutex_);
        RouteFinder finder(graph_);
        std::vector<DijkstraStep> trace;
        Route route = finder.findRoute(startId, destId, policy, &trace);

        json stepsJson = json::array();
        for (const auto& s : trace) {
            json heapArr = json::array();
            for (const auto& h : s.heapContents) {
                heapArr.push_back({{"nodeId", h.nodeId}, {"distance", h.distance}, {"segments", h.segments}});
            }
            json distObj = json::object();
            for (const auto& kv : s.distances) {
                distObj[kv.first] = kv.second;
            }
            json relaxedArr = json::array();
            for (const auto& ev : s.relaxedEdges) {
                relaxedArr.push_back({
                    {"toNodeId", ev.toNodeId},
                    {"pathId", ev.pathId},
                    {"oldDistance", ev.oldDistance < 0 ? json(nullptr) : json(ev.oldDistance)},
                    {"newDistance", ev.newDistance},
                    {"improved", ev.improved}
                });
            }
            stepsJson.push_back({
                {"step", s.step},
                {"currentNodeId", s.currentNodeId},
                {"currentDistance", s.currentDistance},
                {"skippedAlreadyVisited", s.skippedAlreadyVisited},
                {"reachedDestination", s.reachedDestination},
                {"visitedNodes", s.visitedNodes},
                {"heapContents", heapArr},
                {"distances", distObj},
                {"relaxedEdges", relaxedArr}
            });
        }

        sendJson(res, 200, {
            {"route", routeToJson(route)},
            {"stepCount", stepsJson.size()},
            {"steps", stepsJson}
        });
    });

    server.Post("/api/visualize/bfs", [this](const httplib::Request& req, httplib::Response& res) {
        json body;
        if (!parseJsonBody(req, body, res)) return;

        std::string startId = body.value("startId", "");
        std::string destId = body.value("destId", "");
        StepFreePolicy policy = parseStepFreePolicy(body.value("policy", "NONE"));

        std::lock_guard<std::mutex> lock(mutex_);
        RouteFinder finder(graph_);
        std::vector<BfsStep> trace;
        Route route = finder.findFewestStopsRoute(startId, destId, policy, &trace);

        json stepsJson = json::array();
        for (const auto& s : trace) {
            stepsJson.push_back({
                {"step", s.step},
                {"currentNodeId", s.currentNodeId},
                {"reachedDestination", s.reachedDestination},
                {"visitedNodes", s.visitedNodes},
                {"queueContents", s.queueContents},
                {"newlyEnqueued", s.newlyEnqueued}
            });
        }

        sendJson(res, 200, {
            {"route", routeToJson(route)},
            {"stepCount", stepsJson.size()},
            {"steps", stepsJson}
        });
    });

    server.Get("/api/visualize/trie", [this](const httplib::Request& req, httplib::Response& res) {
        std::string q = req.has_param("q") ? req.get_param_value("q") : "";
        std::lock_guard<std::mutex> lock(mutex_);

        std::vector<std::string> matches;
        auto trace = graph_.trie().tracePrefix(q, matches);

        json stepsJson = json::array();
        for (const auto& s : trace) {
            json chArr = json::array();
            for (char c : s.availableChildren) {
                chArr.push_back(std::string(1, c));
            }
            stepsJson.push_back({
                {"step", s.step},
                {"nodeIdx", s.nodeIdx},
                {"prefixSoFar", s.prefixSoFar},
                {"character", s.character == '\0' ? "" : std::string(1, s.character)},
                {"matched", s.matched},
                {"availableChildren", chArr},
                {"matchesAtOrBelow", s.matchesAtOrBelow}
            });
        }

        json matchLocs = json::array();
        for (const auto& id : matches) {
            if (const CampusLocation* loc = graph_.getLocation(id)) {
                matchLocs.push_back(locationToJson(*loc));
            }
        }

        sendJson(res, 200, {
            {"query", q},
            {"trieNodeCount", graph_.trie().nodeCount()},
            {"matches", matchLocs},
            {"steps", stepsJson}
        });
    });

    server.Get("/api/visualize/undo", [this](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mutex_);
        sendJson(res, 200, {
            {"size", graph_.undoStack().size()},
            {"stack", undoStackToJson(graph_)}
        });
    });
}

} // namespace routeadviser
