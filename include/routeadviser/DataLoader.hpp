#pragma once

#include "dsa/CampusGraph.hpp"
#include <string>

namespace routeadviser {

class DataLoader {
public:
    static bool loadFromFile(const std::string& filePath, CampusGraph& outGraph, std::string& outError);
};

} // namespace routeadviser
