#pragma once

#include "dsa/CampusGraph.hpp"
#include "routeadviser/RouteFinder.hpp"
#include "third_party/httplib.h"
#include "third_party/json.hpp"

#include <mutex>
#include <string>

namespace routeadviser {

class RouteAdviserApp {
public:
    explicit RouteAdviserApp(std::string dataFilePath);

    bool init(std::string& outError);
    void registerRoutes(httplib::Server& server);

    static nlohmann::json locationToJson(const CampusLocation& loc);
    static nlohmann::json pathToJson(const CampusPath& path);
    static nlohmann::json routeToJson(const Route& route);
    static nlohmann::json connectivityToJson(const CampusGraph& graph);
    static nlohmann::json undoStackToJson(const CampusGraph& graph);

private:
    std::string dataFilePath_;
    CampusGraph graph_;
    mutable std::mutex mutex_;
};

} // namespace routeadviser
