#include "routeadviser/ApiHandlers.hpp"
#include "third_party/httplib.h"

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::string dataPath = "data/campus-data.json";
    int port = 8080;
    if (argc >= 2) dataPath = argv[1];
    if (argc >= 3) port = std::stoi(argv[2]);

    routeadviser::RouteAdviserApp app(dataPath);
    std::string err;
    if (!app.init(err)) {
        std::cerr << "Failed to initialize campus data: " << err << "\n";
        return 1;
    }

    httplib::Server server;
    app.registerRoutes(server);

    if (!server.set_mount_point("/", "./web")) {
        std::cerr << "Warning: ./web directory not found; serving API endpoints only.\n";
    }

    std::cout << "Accessible Route Adviser C++17 Server running at http://localhost:" << port << "\n";
    std::cout << "Press Ctrl+C to stop.\n";
    if (!server.listen("0.0.0.0", port)) {
        std::cerr << "Failed to listen on port " << port << "\n";
        return 1;
    }
    return 0;
}
