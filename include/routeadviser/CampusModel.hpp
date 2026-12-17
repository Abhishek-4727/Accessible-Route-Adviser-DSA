#pragma once

#include <string>
#include <vector>

namespace routeadviser {

enum class LocationType { BUILDING, GATE };

enum class AvailabilityStatus { YES, NO, UNKNOWN, NOT_APPLICABLE };

enum class StepFreeStatus { YES, NO, UNKNOWN };

enum class StepFreePolicy { NONE, AVOID_KNOWN_NO, CONFIRMED_ONLY };

enum class RouteStatus {
    FOUND,
    BLOCKED_BY_ACCESSIBILITY,
    BLOCKED_BY_CLOSURES,
    NO_CONNECTION,
    INVALID_INPUT
};

enum class StepFreeConfidence {
    CONFIRMED_STEP_FREE,
    POSSIBLY_STEP_FREE,
    NOT_STEP_FREE
};

inline std::string toString(LocationType t) {
    return t == LocationType::GATE ? "GATE" : "BUILDING";
}

inline std::string toString(AvailabilityStatus s) {
    switch (s) {
        case AvailabilityStatus::YES: return "YES";
        case AvailabilityStatus::NO: return "NO";
        case AvailabilityStatus::UNKNOWN: return "UNKNOWN";
        case AvailabilityStatus::NOT_APPLICABLE: return "NOT_APPLICABLE";
    }
    return "UNKNOWN";
}

inline std::string toString(StepFreeStatus s) {
    switch (s) {
        case StepFreeStatus::YES: return "YES";
        case StepFreeStatus::NO: return "NO";
        case StepFreeStatus::UNKNOWN: return "UNKNOWN";
    }
    return "UNKNOWN";
}

inline std::string toString(StepFreePolicy p) {
    switch (p) {
        case StepFreePolicy::NONE: return "NONE";
        case StepFreePolicy::AVOID_KNOWN_NO: return "AVOID_KNOWN_NO";
        case StepFreePolicy::CONFIRMED_ONLY: return "CONFIRMED_ONLY";
    }
    return "NONE";
}

inline std::string toString(RouteStatus s) {
    switch (s) {
        case RouteStatus::FOUND: return "FOUND";
        case RouteStatus::BLOCKED_BY_ACCESSIBILITY: return "BLOCKED_BY_ACCESSIBILITY";
        case RouteStatus::BLOCKED_BY_CLOSURES: return "BLOCKED_BY_CLOSURES";
        case RouteStatus::NO_CONNECTION: return "NO_CONNECTION";
        case RouteStatus::INVALID_INPUT: return "INVALID_INPUT";
    }
    return "INVALID_INPUT";
}

inline std::string toString(StepFreeConfidence c) {
    switch (c) {
        case StepFreeConfidence::CONFIRMED_STEP_FREE: return "CONFIRMED_STEP_FREE";
        case StepFreeConfidence::POSSIBLY_STEP_FREE: return "POSSIBLY_STEP_FREE";
        case StepFreeConfidence::NOT_STEP_FREE: return "NOT_STEP_FREE";
    }
    return "POSSIBLY_STEP_FREE";
}

inline LocationType parseLocationType(const std::string& s) {
    return s == "GATE" ? LocationType::GATE : LocationType::BUILDING;
}

inline AvailabilityStatus parseAvailabilityStatus(const std::string& s) {
    if (s == "YES") return AvailabilityStatus::YES;
    if (s == "NO") return AvailabilityStatus::NO;
    if (s == "NOT_APPLICABLE") return AvailabilityStatus::NOT_APPLICABLE;
    return AvailabilityStatus::UNKNOWN;
}

inline StepFreeStatus parseStepFreeStatus(const std::string& s) {
    if (s == "YES") return StepFreeStatus::YES;
    if (s == "NO") return StepFreeStatus::NO;
    return StepFreeStatus::UNKNOWN;
}

inline StepFreePolicy parseStepFreePolicy(const std::string& s) {
    if (s == "AVOID_KNOWN_NO") return StepFreePolicy::AVOID_KNOWN_NO;
    if (s == "CONFIRMED_ONLY") return StepFreePolicy::CONFIRMED_ONLY;
    return StepFreePolicy::NONE;
}

struct CampusMetadata {
    int schemaVersion = 1;
    std::string description;
    std::string disclaimer;
};

struct CampusLocation {
    std::string id;
    std::string name;
    LocationType type = LocationType::BUILDING;
    AvailabilityStatus rampAvailable = AvailabilityStatus::UNKNOWN;
    AvailabilityStatus stairsAvailable = AvailabilityStatus::UNKNOWN;
    AvailabilityStatus liftAvailable = AvailabilityStatus::UNKNOWN;
    std::string dataSource = "STUDENT_KNOWLEDGE";
    bool verified = false;
    std::string description;
    double layoutX = 0.0;
    double layoutY = 0.0;
};

struct CampusPath {
    std::string id;
    std::string from;
    std::string to;
    double distanceMeters = 0.0;
    bool isClosed = false;
    StepFreeStatus stepFree = StepFreeStatus::UNKNOWN;

    std::string otherEnd(const std::string& nodeId) const {
        if (from == nodeId) return to;
        if (to == nodeId) return from;
        return "";
    }
};

struct PathToggleAction {
    std::string pathId;
    bool previousClosed = false;
    bool newClosed = false;
};

struct Route {
    RouteStatus status = RouteStatus::INVALID_INPUT;
    StepFreePolicy policyUsed = StepFreePolicy::NONE;
    std::vector<std::string> orderedLocationIds;
    std::vector<CampusPath> orderedPaths;
    double totalDistanceMeters = 0.0;
    StepFreeConfidence stepFreeConfidence = StepFreeConfidence::CONFIRMED_STEP_FREE;
    std::string explanation;

    bool isFound() const { return status == RouteStatus::FOUND; }
    int segmentCount() const { return static_cast<int>(orderedPaths.size()); }

    static Route noRoute(RouteStatus status, StepFreePolicy policy, const std::string& explanation) {
        Route r;
        r.status = status;
        r.policyUsed = policy;
        r.totalDistanceMeters = 0.0;
        r.explanation = explanation;
        return r;
    }

    static Route sameLocation(const std::string& locationId, StepFreePolicy policy) {
        Route r;
        r.status = RouteStatus::FOUND;
        r.policyUsed = policy;
        r.orderedLocationIds.push_back(locationId);
        r.totalDistanceMeters = 0.0;
        r.stepFreeConfidence = StepFreeConfidence::CONFIRMED_STEP_FREE;
        r.explanation = "Start and destination are the same location. No travel needed.";
        return r;
    }
};

struct RouteComparison {
    Route shortest;
    Route accessible;
    Route fewestStops;
    bool identicalShortestAndAccessible = false;
    double extraMeters = 0.0;
    int extraMinutes = 0;
    std::string advisory;
};

} // namespace routeadviser
