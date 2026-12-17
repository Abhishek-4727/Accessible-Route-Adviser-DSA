#include "routeadviser/DataLoader.hpp"
#include "third_party/json.hpp"

#include <fstream>

namespace routeadviser {

bool DataLoader::loadFromFile(const std::string& filePath, CampusGraph& outGraph, std::string& outError) {
    std::ifstream ifs(filePath);
    if (!ifs.is_open()) {
        outError = "Could not open campus data file: " + filePath;
        return false;
    }

    nlohmann::json root;
    try {
        ifs >> root;
    } catch (const std::exception& e) {
        outError = std::string("JSON parse error: ") + e.what();
        return false;
    }

    outGraph.clear();

    if (root.contains("metadata") && root["metadata"].is_object()) {
        const auto& m = root["metadata"];
        CampusMetadata meta;
        meta.schemaVersion = m.value("schemaVersion", 1);
        meta.description = m.value("description", "");
        meta.disclaimer = m.value("disclaimer", "");
        outGraph.setMetadata(meta);
    }

    if (!root.contains("locations") || !root["locations"].is_array()) {
        outError = "Missing 'locations' array in campus data.";
        return false;
    }

    for (const auto& item : root["locations"]) {
        CampusLocation loc;
        loc.id = item.value("id", "");
        loc.name = item.value("name", "");
        loc.type = parseLocationType(item.value("type", "BUILDING"));
        loc.rampAvailable = parseAvailabilityStatus(item.value("rampAvailable", "UNKNOWN"));
        loc.stairsAvailable = parseAvailabilityStatus(item.value("stairsAvailable", "UNKNOWN"));
        loc.liftAvailable = parseAvailabilityStatus(item.value("liftAvailable", "UNKNOWN"));
        loc.dataSource = item.value("dataSource", "STUDENT_KNOWLEDGE");
        loc.verified = item.value("verified", false);
        if (item.contains("description") && item["description"].is_string()) {
            loc.description = item["description"].get<std::string>();
        }
        loc.layoutX = item.value("layoutX", 0.0);
        loc.layoutY = item.value("layoutY", 0.0);
        outGraph.addLocation(loc);
    }

    if (!root.contains("paths") || !root["paths"].is_array()) {
        outError = "Missing 'paths' array in campus data.";
        return false;
    }

    for (const auto& item : root["paths"]) {
        CampusPath p;
        p.id = item.value("id", "");
        p.from = item.value("from", "");
        p.to = item.value("to", "");
        p.distanceMeters = item.value("distanceMeters", 0.0);
        if (item.contains("isClosed") && item["isClosed"].is_boolean()) {
            p.isClosed = item["isClosed"].get<bool>();
        } else if (item.contains("closed") && item["closed"].is_boolean()) {
            p.isClosed = item["closed"].get<bool>();
        } else {
            p.isClosed = false;
        }
        p.stepFree = parseStepFreeStatus(item.value("stepFree", "UNKNOWN"));
        outGraph.addPath(p);
    }

    return true;
}

} // namespace routeadviser
