#pragma once

#include "dsa/CampusGraph.hpp"
#include "routeadviser/CampusModel.hpp"

#include <string>
#include <vector>

namespace routeadviser {

struct HeapSnapshotItem {
    std::string nodeId;
    double distance = 0.0;
    int segments = 0;
};

struct RelaxedEdgeEvent {
    std::string toNodeId;
    std::string pathId;
    double oldDistance = -1.0; // -1 means infinity
    double newDistance = 0.0;
    bool improved = false;
};

struct DijkstraStep {
    int step = 0;
    std::string currentNodeId;
    double currentDistance = 0.0;
    bool skippedAlreadyVisited = false;
    bool reachedDestination = false;
    std::vector<std::string> visitedNodes;
    std::vector<HeapSnapshotItem> heapContents;
    std::vector<std::pair<std::string, double>> distances; // only finite nodes
    std::vector<RelaxedEdgeEvent> relaxedEdges;
};

struct BfsStep {
    int step = 0;
    std::string currentNodeId;
    bool reachedDestination = false;
    std::vector<std::string> visitedNodes;
    std::vector<std::string> queueContents;
    std::vector<std::string> newlyEnqueued;
};

class RouteFinder {
public:
    explicit RouteFinder(const CampusGraph& graph) : graph_(graph) {}

    /** Dijkstra shortest route under the given policy (matches Java tie-breaking & diagnostics). */
    Route findRoute(const std::string& startId,
                    const std::string& destId,
                    StepFreePolicy policy,
                    std::vector<DijkstraStep>* outTrace = nullptr) const;

    /** BFS fewest-stops route using custom Queue. */
    Route findFewestStopsRoute(const std::string& startId,
                               const std::string& destId,
                               StepFreePolicy policy = StepFreePolicy::NONE,
                               std::vector<BfsStep>* outTrace = nullptr) const;

    /** Computes shortest, accessible, fewest-stops, and comparison advisory. */
    RouteComparison compareRoutes(const std::string& startId,
                                  const std::string& destId,
                                  StepFreePolicy accessiblePolicy) const;

    static StepFreeConfidence computeConfidence(const std::vector<CampusPath>& paths);
    static std::string policyLabel(StepFreePolicy policy);

private:
    const CampusGraph& graph_;

    struct DijkstraInternalResult {
        bool found = false;
        std::vector<std::string> locationIds;
        std::vector<CampusPath> paths;
        double totalDistance = 0.0;
    };

    static bool isBlank(const std::string& s);
    static bool isEdgeEligible(const CampusPath& edge, StepFreePolicy policy);
    static int comparePathIdLists(const std::vector<std::string>& a, const std::vector<std::string>& b);

    DijkstraInternalResult runDijkstra(int startIdx,
                                       int destIdx,
                                       StepFreePolicy policy,
                                       std::vector<DijkstraStep>* outTrace) const;

    DijkstraInternalResult runDijkstraIgnoringClosures(int startIdx, int destIdx) const;

    Route diagnoseFailure(const std::string& startId,
                          const std::string& destId,
                          StepFreePolicy policy) const;

    Route buildFoundRoute(const std::string& startId,
                          const std::string& destId,
                          const DijkstraInternalResult& res,
                          StepFreePolicy policy) const;

    std::string generateExplanation(const DijkstraInternalResult& res,
                                    StepFreePolicy policy,
                                    const std::string& startId,
                                    const std::string& destId,
                                    StepFreeConfidence confidence) const;

    static std::string generateComparisonAdvisory(const Route& shortest,
                                                    const Route& accessible);
};

} // namespace routeadviser
