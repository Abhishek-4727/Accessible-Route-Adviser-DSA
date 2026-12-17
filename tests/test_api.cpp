#include "routeadviser/ApiHandlers.hpp"
#include "third_party/httplib.h"
#include "third_party/json.hpp"

#include <chrono>
#include <iostream>
#include <string>
#include <thread>

using json = nlohmann::json;

static int g_run = 0;
static int g_fail = 0;

#define CHECK(cond, msg)                                                                        \
    do {                                                                                        \
        ++g_run;                                                                                \
        if (!(cond)) {                                                                          \
            ++g_fail;                                                                           \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " - " << (msg) << "\n";   \
        }                                                                                       \
    } while (0)

int main() {
    routeadviser::RouteAdviserApp app("data/campus-data.json");
    std::string err;
    CHECK(app.init(err), "Init app: " + err);

    httplib::Server server;
    app.registerRoutes(server);
    CHECK(server.set_mount_point("/", "./web"), "Mount ./web");

    const int port = 18080;
    std::thread serverThread([&]() {
        server.listen("127.0.0.1", port);
    });

    // Wait until server is ready
    httplib::Client cli("127.0.0.1", port);
    cli.set_connection_timeout(2, 0);
    bool ready = false;
    for (int i = 0; i < 40; ++i) {
        if (auto res = cli.Get("/api/health")) {
            if (res->status == 200) {
                ready = true;
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    CHECK(ready, "Server became ready on 127.0.0.1:18080");

    if (ready) {
        // 1. /api/health
        {
            auto res = cli.Get("/api/health");
            CHECK(res && res->status == 200, "GET /api/health 200");
            auto j = json::parse(res->body);
            CHECK(j["locations"] == 24 && j["paths"] == 34, "Health reports 24 locations and 34 paths");
        }

        // 2. /api/campus
        {
            auto res = cli.Get("/api/campus");
            CHECK(res && res->status == 200, "GET /api/campus 200");
            auto j = json::parse(res->body);
            CHECK(j["locations"].size() == 24, "Campus has 24 locations");
            CHECK(j["paths"].size() == 34, "Campus has 34 paths");
            CHECK(j["connectivity"]["componentCount"] == 2, "Initial connectivity 2 components");
        }

        // 3. POST /api/route (CSE -> EEE detour)
        {
            json reqBody = {{"startId", "cse_dept"}, {"destId", "eee_dept"}, {"policy", "AVOID_KNOWN_NO"}};
            auto res = cli.Post("/api/route", reqBody.dump(), "application/json");
            CHECK(res && res->status == 200, "POST /api/route 200");
            auto j = json::parse(res->body);
            CHECK(j["shortest"]["found"] == true && j["shortest"]["totalDistanceMeters"] == 150,
                  "CSE -> EEE shortest is 150m");
            CHECK(j["accessible"]["found"] == true && j["accessible"]["totalDistanceMeters"] > 150,
                  "CSE -> EEE accessible detours (> 150m)");
            CHECK(j["fewestStops"]["found"] == true && j["fewestStops"]["segmentCount"] == 1,
                  "CSE -> EEE BFS fewest stops = 1");
            CHECK(j["identicalShortestAndAccessible"] == false, "Detour is not identical");
        }

        // 4. GET /api/search?q=ma (Trie autocomplete)
        {
            auto res = cli.Get("/api/search?q=ma");
            CHECK(res && res->status == 200, "GET /api/search?q=ma 200");
            auto j = json::parse(res->body);
            CHECK(j["count"] >= 3, "Trie search 'ma' finds Main Gate, Main Canteen, Maths Dept");
        }

        // 5. Toggle path + Undo + Connectivity
        {
            auto t1 = cli.Post("/api/paths/toggle", json({{"pathId", "path_001"}}).dump(), "application/json");
            auto t2 = cli.Post("/api/paths/toggle", json({{"pathId", "path_032"}}).dump(), "application/json");
            CHECK(t1 && t1->status == 200 && t2 && t2->status == 200, "Toggle path_001 and path_032");
            auto j2 = json::parse(t2->body);
            CHECK(j2["undoCount"] == 2, "Undo stack size = 2");
            CHECK(j2["connectivity"]["componentCount"] == 3, "Connectivity = 3 after isolating Main Gate");

            auto connRes = cli.Get("/api/connectivity");
            CHECK(connRes && connRes->status == 200, "GET /api/connectivity 200");
            CHECK(json::parse(connRes->body)["componentCount"] == 3, "Connectivity endpoint reports 3");

            auto u1 = cli.Post("/api/paths/undo", "", "application/json");
            CHECK(u1 && u1->status == 200, "Undo 1 succeeds");
            auto ju1 = json::parse(u1->body);
            CHECK(ju1["restored"]["pathId"] == "path_032", "Undo 1 restores path_032");
            CHECK(ju1["connectivity"]["componentCount"] == 2, "Connectivity back to 2");

            auto rst = cli.Post("/api/paths/reset", "", "application/json");
            CHECK(rst && rst->status == 200, "Reset paths succeeds");
            CHECK(json::parse(rst->body)["undoCount"] == 0, "Undo stack cleared on reset");
        }

        // 6. Visualization endpoints (Dijkstra, BFS, Trie, Undo)
        {
            auto vd = cli.Post("/api/visualize/dijkstra",
                               json({{"startId", "main_gate"}, {"destId", "cse_dept"}, {"policy", "NONE"}}).dump(),
                               "application/json");
            CHECK(vd && vd->status == 200, "POST /api/visualize/dijkstra 200");
            auto jd = json::parse(vd->body);
            CHECK(jd["steps"].size() > 0 && jd["route"]["found"] == true, "Dijkstra trace non-empty & found");

            auto vb = cli.Post("/api/visualize/bfs",
                               json({{"startId", "main_gate"}, {"destId", "cse_dept"}, {"policy", "NONE"}}).dump(),
                               "application/json");
            CHECK(vb && vb->status == 200, "POST /api/visualize/bfs 200");
            auto jb = json::parse(vb->body);
            CHECK(jb["steps"].size() > 0 && jb["route"]["found"] == true, "BFS trace non-empty & found");

            auto vt = cli.Get("/api/visualize/trie?q=lib");
            CHECK(vt && vt->status == 200, "GET /api/visualize/trie?q=lib 200");
            auto jt = json::parse(vt->body);
            CHECK(jt["steps"].size() == 4 && jt["matches"].size() == 1, "Trie trace for 'lib' finds Library");

            auto vu = cli.Get("/api/visualize/undo");
            CHECK(vu && vu->status == 200, "GET /api/visualize/undo 200");
        }

        // 7. Static web page
        {
            auto w = cli.Get("/");
            CHECK(w && w->status == 200 && w->body.find("Accessible Route Adviser") != std::string::npos,
                  "GET / serves web/index.html");
        }
    }

    server.stop();
    if (serverThread.joinable()) serverThread.join();

    std::cout << "API Tests run: " << g_run << ", Failed: " << g_fail << "\n";
    return g_fail == 0 ? 0 : 1;
}
