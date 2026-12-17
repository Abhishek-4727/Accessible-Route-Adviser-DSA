#include "routeadviser/RouteFinder.hpp"
#include "dsa/MinHeap.hpp"
#include "dsa/Queue.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>

namespace routeadviser {

namespace {

struct DijkstraQueueEntry {
    double distance = 0.0;
    int segments = 0;
    std::vector<std::string> pathIds;
    int nodeIdx = -1;
};

int compareLists(const std::vector<std::string>& a, const std::vector<std::string>& b) {
    std::size_t len = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < len; ++i) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.size() < b.size()) return -1;
    if (a.size() > b.size()) return 1;
    return 0;
}

struct DijkstraEntryLess {
    bool operator()(const DijkstraQueueEntry& a, const DijkstraQueueEntry& b) const {
        if (a.distance != b.distance) return a.distance < b.distance;
        if (a.segments != b.segments) return a.segments < b.segments;
        return compareLists(a.pathIds, b.pathIds) < 0;
    }
};

struct SimpleHeapEntry {
    double distance = 0.0;
    int nodeIdx = -1;
};

struct SimpleEntryLess {
    bool operator()(const SimpleHeapEntry& a, const SimpleHeapEntry& b) const {
        return a.distance < b.distance;
    }
};

std::string flagLabel(AvailabilityStatus status) {
    switch (status) {
        case AvailabilityStatus::YES: return "Yes";
        case AvailabilityStatus::NO: return "No";
        case AvailabilityStatus::UNKNOWN: return "Unknown";
        case AvailabilityStatus::NOT_APPLICABLE: return "N/A";
    }
    return "Unknown";
}

std::string confidenceLabel(StepFreeConfidence c) {
    switch (c) {
        case StepFreeConfidence::CONFIRMED_STEP_FREE:
            return "Confirmed step-free (all segments verified YES)";
        case StepFreeConfidence::POSSIBLY_STEP_FREE:
            return "Possibly step-free (no confirmed obstacles, but some segments unknown)";
        case StepFreeConfidence::NOT_STEP_FREE:
            return "Not step-free (at least one segment confirmed NO)";
    }
    return "";
}

bool routesAreIdentical(const Route& a, const Route& b) {
    if (!a.isFound() || !b.isFound()) return false;
    if (a.orderedPaths.size() != b.orderedPaths.size()) return false;
    for (std::size_t i = 0; i < a.orderedPaths.size(); ++i) {
        if (a.orderedPaths[i].id != b.orderedPaths[i].id) return false;
    }
    return true;
}

} // namespace

bool RouteFinder::isBlank(const std::string& s) {
    for (unsigned char c : s) {
        if (!std::isspace(c)) return false;
    }
    return true;
}

bool RouteFinder::isEdgeEligible(const CampusPath& edge, StepFreePolicy policy) {
    switch (policy) {
        case StepFreePolicy::NONE:
            return true;
        case StepFreePolicy::AVOID_KNOWN_NO:
            return edge.stepFree != StepFreeStatus::NO;
        case StepFreePolicy::CONFIRMED_ONLY:
            return edge.stepFree == StepFreeStatus::YES;
    }
    return true;
}

int RouteFinder::comparePathIdLists(const std::vector<std::string>& a, const std::vector<std::string>& b) {
    return compareLists(a, b);
}

StepFreeConfidence RouteFinder::computeConfidence(const std::vector<CampusPath>& paths) {
    if (paths.empty()) return StepFreeConfidence::CONFIRMED_STEP_FREE;
    bool hasNo = false;
    bool hasUnknown = false;
    for (const auto& p : paths) {
        if (p.stepFree == StepFreeStatus::NO) hasNo = true;
        if (p.stepFree == StepFreeStatus::UNKNOWN) hasUnknown = true;
    }
    if (hasNo) return StepFreeConfidence::NOT_STEP_FREE;
    if (hasUnknown) return StepFreeConfidence::POSSIBLY_STEP_FREE;
    return StepFreeConfidence::CONFIRMED_STEP_FREE;
}

std::string RouteFinder::policyLabel(StepFreePolicy policy) {
    switch (policy) {
        case StepFreePolicy::NONE: return "Shortest distance, no step-free filtering";
        case StepFreePolicy::AVOID_KNOWN_NO: return "Avoid known non-step-free paths";
        case StepFreePolicy::CONFIRMED_ONLY: return "Confirmed step-free paths only";
    }
    return "";
}

Route RouteFinder::findRoute(const std::string& startId,
                             const std::string& destId,
                             StepFreePolicy policy,
                             std::vector<DijkstraStep>* outTrace) const {
    if (outTrace) outTrace->clear();

    if (isBlank(startId) || isBlank(destId)) {
        return Route::noRoute(RouteStatus::INVALID_INPUT, policy,
                              "Start and destination location IDs must be provided.");
    }
    int startIdx = graph_.locationIndex(startId);
    if (startIdx < 0) {
        return Route::noRoute(RouteStatus::INVALID_INPUT, policy,
                              "Unknown start location: '" + startId + "'.");
    }
    int destIdx = graph_.locationIndex(destId);
    if (destIdx < 0) {
        return Route::noRoute(RouteStatus::INVALID_INPUT, policy,
                              "Unknown destination location: '" + destId + "'.");
    }
    if (startIdx == destIdx) {
        return Route::sameLocation(startId, policy);
    }

    DijkstraInternalResult result = runDijkstra(startIdx, destIdx, policy, outTrace);
    if (result.found) {
        return buildFoundRoute(startId, destId, result, policy);
    }
    return diagnoseFailure(startId, destId, policy);
}

RouteFinder::DijkstraInternalResult RouteFinder::runDijkstra(
    int startIdx, int destIdx, StepFreePolicy policy, std::vector<DijkstraStep>* outTrace) const {
    const int n = static_cast<int>(graph_.locationCount());
    std::vector<bool> hasDist(n, false);
    std::vector<double> dist(n, 0.0);
    std::vector<int> segCount(n, 0);
    std::vector<std::vector<std::string>> pathIdSeq(n);
    std::vector<int> prevNode(n, -1);
    std::vector<int> prevPathIdx(n, -1);
    std::vector<bool> visited(n, false);

    dsa::MinHeap<DijkstraQueueEntry, DijkstraEntryLess> heap;

    hasDist[startIdx] = true;
    dist[startIdx] = 0.0;
    segCount[startIdx] = 0;
    heap.push(DijkstraQueueEntry{0.0, 0, {}, startIdx});

    std::vector<std::string> visitedOrder;
    int stepCounter = 0;

    while (!heap.empty()) {
        DijkstraQueueEntry current = heap.pop();
        int u = current.nodeIdx;

        if (visited[u]) {
            if (outTrace) {
                DijkstraStep step;
                step.step = stepCounter++;
                step.currentNodeId = graph_.getLocationByIndex(u).id;
                step.currentDistance = current.distance;
                step.skippedAlreadyVisited = true;
                step.visitedNodes = visitedOrder;
                for (const auto& item : heap.snapshot()) {
                    step.heapContents.push_back({graph_.getLocationByIndex(item.nodeIdx).id, item.distance, item.segments});
                }
                for (int i = 0; i < n; ++i) {
                    if (hasDist[i]) step.distances.emplace_back(graph_.getLocationByIndex(i).id, dist[i]);
                }
                outTrace->push_back(std::move(step));
            }
            continue;
        }

        visited[u] = true;
        const std::string& uId = graph_.getLocationByIndex(u).id;
        visitedOrder.push_back(uId);

        DijkstraStep step;
        if (outTrace) {
            step.step = stepCounter++;
            step.currentNodeId = uId;
            step.currentDistance = current.distance;
            step.skippedAlreadyVisited = false;
            step.visitedNodes = visitedOrder;
        }

        if (u == destIdx) {
            if (outTrace) {
                step.reachedDestination = true;
                for (const auto& item : heap.snapshot()) {
                    step.heapContents.push_back({graph_.getLocationByIndex(item.nodeIdx).id, item.distance, item.segments});
                }
                for (int i = 0; i < n; ++i) {
                    if (hasDist[i]) step.distances.emplace_back(graph_.getLocationByIndex(i).id, dist[i]);
                }
                outTrace->push_back(std::move(step));
            }

            // Reconstruct path
            DijkstraInternalResult res;
            res.found = true;
            std::vector<int> revNodes;
            std::vector<int> revPaths;
            int cur = destIdx;
            while (cur != startIdx) {
                revNodes.push_back(cur);
                if (prevNode[cur] < 0 || prevPathIdx[cur] < 0) {
                    res.found = false;
                    return res;
                }
                revPaths.push_back(prevPathIdx[cur]);
                cur = prevNode[cur];
            }
            revNodes.push_back(startIdx);

            for (int i = static_cast<int>(revNodes.size()) - 1; i >= 0; --i) {
                res.locationIds.push_back(graph_.getLocationByIndex(revNodes[i]).id);
            }
            for (int i = static_cast<int>(revPaths.size()) - 1; i >= 0; --i) {
                const CampusPath& cp = graph_.getPathByIndex(revPaths[i]);
                res.paths.push_back(cp);
                res.totalDistance += cp.distanceMeters;
            }
            return res;
        }

        for (int edgeIdx : graph_.getEdgeIndices(u)) {
            const CampusPath& edge = graph_.getPathByIndex(edgeIdx);
            if (edge.isClosed) continue;
            if (!isEdgeEligible(edge, policy)) continue;

            std::string neighborId = edge.otherEnd(uId);
            if (neighborId.empty()) continue;
            int v = graph_.locationIndex(neighborId);
            if (v < 0 || visited[v]) continue;

            double newDist = current.distance + edge.distanceMeters;
            int newSegs = current.segments + 1;
            std::vector<std::string> newPathIds = current.pathIds;
            newPathIds.push_back(edge.id);

            bool isBetter = false;
            if (!hasDist[v]) {
                isBetter = true;
            } else if (newDist < dist[v]) {
                isBetter = true;
            } else if (newDist == dist[v]) {
                if (newSegs < segCount[v]) {
                    isBetter = true;
                } else if (newSegs == segCount[v] && compareLists(newPathIds, pathIdSeq[v]) < 0) {
                    isBetter = true;
                }
            }

            if (outTrace) {
                RelaxedEdgeEvent ev;
                ev.toNodeId = neighborId;
                ev.pathId = edge.id;
                ev.oldDistance = hasDist[v] ? dist[v] : -1.0;
                ev.newDistance = newDist;
                ev.improved = isBetter;
                step.relaxedEdges.push_back(std::move(ev));
            }

            if (isBetter) {
                hasDist[v] = true;
                dist[v] = newDist;
                segCount[v] = newSegs;
                pathIdSeq[v] = newPathIds;
                prevNode[v] = u;
                prevPathIdx[v] = edgeIdx;
                heap.push(DijkstraQueueEntry{newDist, newSegs, std::move(newPathIds), v});
            }
        }

        if (outTrace) {
            for (const auto& item : heap.snapshot()) {
                step.heapContents.push_back({graph_.getLocationByIndex(item.nodeIdx).id, item.distance, item.segments});
            }
            for (int i = 0; i < n; ++i) {
                if (hasDist[i]) step.distances.emplace_back(graph_.getLocationByIndex(i).id, dist[i]);
            }
            outTrace->push_back(std::move(step));
        }
    }

    return DijkstraInternalResult{};
}

RouteFinder::DijkstraInternalResult RouteFinder::runDijkstraIgnoringClosures(int startIdx, int destIdx) const {
    const int n = static_cast<int>(graph_.locationCount());
    std::vector<bool> hasDist(n, false);
    std::vector<double> dist(n, 0.0);
    std::vector<bool> visited(n, false);
    std::vector<int> prevNode(n, -1);
    std::vector<int> prevPathIdx(n, -1);

    dsa::MinHeap<SimpleHeapEntry, SimpleEntryLess> heap;
    hasDist[startIdx] = true;
    dist[startIdx] = 0.0;
    heap.push(SimpleHeapEntry{0.0, startIdx});

    while (!heap.empty()) {
        SimpleHeapEntry current = heap.pop();
        int u = current.nodeIdx;
        if (visited[u]) continue;
        visited[u] = true;

        if (u == destIdx) {
            DijkstraInternalResult res;
            res.found = true;
            return res;
        }

        const std::string& uId = graph_.getLocationByIndex(u).id;
        for (int edgeIdx : graph_.getEdgeIndices(u)) {
            const CampusPath& edge = graph_.getPathByIndex(edgeIdx);
            std::string neighborId = edge.otherEnd(uId);
            if (neighborId.empty()) continue;
            int v = graph_.locationIndex(neighborId);
            if (v < 0 || visited[v]) continue;

            double newDist = current.distance + edge.distanceMeters;
            if (!hasDist[v] || newDist < dist[v]) {
                hasDist[v] = true;
                dist[v] = newDist;
                prevNode[v] = u;
                prevPathIdx[v] = edgeIdx;
                heap.push(SimpleHeapEntry{newDist, v});
            }
        }
    }
    return DijkstraInternalResult{};
}

Route RouteFinder::diagnoseFailure(const std::string& startId,
                                   const std::string& destId,
                                   StepFreePolicy policy) const {
    int startIdx = graph_.locationIndex(startId);
    int destIdx = graph_.locationIndex(destId);
    std::string startName = graph_.getLocationByIndex(startIdx).name;
    std::string destName = graph_.getLocationByIndex(destIdx).name;

    DijkstraInternalResult withNone = runDijkstra(startIdx, destIdx, StepFreePolicy::NONE, nullptr);
    if (!withNone.found) {
        DijkstraInternalResult ignoringClosures = runDijkstraIgnoringClosures(startIdx, destIdx);
        if (ignoringClosures.found) {
            return Route::noRoute(
                RouteStatus::BLOCKED_BY_CLOSURES, policy,
                "No route from '" + startName + "' to '" + destName +
                "' is available. All routes are blocked by path closures.");
        }
        return Route::noRoute(
            RouteStatus::NO_CONNECTION, policy,
            "'" + startName + "' and '" + destName + "' are not connected in the campus graph.");
    }

    return Route::noRoute(
        RouteStatus::BLOCKED_BY_ACCESSIBILITY, policy,
        "A route exists from '" + startName + "' to '" + destName +
        "', but no route satisfies the '" + policyLabel(policy) + "' step-free requirement.");
}

Route RouteFinder::buildFoundRoute(const std::string& startId,
                                   const std::string& destId,
                                   const DijkstraInternalResult& res,
                                   StepFreePolicy policy) const {
    StepFreeConfidence conf = computeConfidence(res.paths);
    std::string explanation = generateExplanation(res, policy, startId, destId, conf);
    Route r;
    r.status = RouteStatus::FOUND;
    r.policyUsed = policy;
    r.orderedLocationIds = res.locationIds;
    r.orderedPaths = res.paths;
    r.totalDistanceMeters = res.totalDistance;
    r.stepFreeConfidence = conf;
    r.explanation = explanation;
    return r;
}

std::string RouteFinder::generateExplanation(const DijkstraInternalResult& res,
                                             StepFreePolicy policy,
                                             const std::string& startId,
                                             const std::string& destId,
                                             StepFreeConfidence confidence) const {
    std::ostringstream sb;
    const CampusLocation* startLoc = graph_.getLocation(startId);
    const CampusLocation* destLoc = graph_.getLocation(destId);
    std::string startName = startLoc ? startLoc->name : startId;
    std::string destName = destLoc ? destLoc->name : destId;

    int estMinutes = std::max(1, static_cast<int>(std::llround(res.totalDistance / 70.0)));

    sb << "ROUTE: " << startName << " -> " << destName << "\n";
    sb << "Policy: " << policyLabel(policy) << "\n\n";
    sb << "Summary: " << static_cast<long long>(std::llround(res.totalDistance))
       << " m total distance | ~" << estMinutes << " min walk | "
       << res.paths.size() << " path segment(s)\n";
    sb << "Step-Free Status: " << confidenceLabel(confidence) << "\n\n";

    sb << "Step-by-Step Directions:\n";
    for (std::size_t i = 0; i < res.paths.size(); ++i) {
        const CampusPath& p = res.paths[i];
        const CampusLocation* fLoc = graph_.getLocation(res.locationIds[i]);
        const CampusLocation* tLoc = graph_.getLocation(res.locationIds[i + 1]);
        std::string fromName = fLoc ? fLoc->name : res.locationIds[i];
        std::string toName = tLoc ? tLoc->name : res.locationIds[i + 1];
        std::string sfBadge;
        switch (p.stepFree) {
            case StepFreeStatus::YES: sfBadge = "Step-free paved path"; break;
            case StepFreeStatus::NO: sfBadge = "Steps / stairs present (NOT step-free)"; break;
            case StepFreeStatus::UNKNOWN: sfBadge = "Unverified step-free status"; break;
        }
        sb << "  Leg " << (i + 1) << ": Walk " << static_cast<long long>(std::llround(p.distanceMeters))
           << " m from " << fromName << " to " << toName
           << "\n        [" << sfBadge << " | Path ID: " << p.id << "]\n";
    }

    auto appendBuildingNote = [&](const CampusLocation* loc, const std::string& label) {
        if (!loc || loc->type == LocationType::GATE) return;
        sb << "\n" << label << " building notes (" << loc->name << "):\n";
        sb << "  - Entrance ramp: " << flagLabel(loc->rampAvailable) << "\n";
        sb << "  - Stairs to floors: " << flagLabel(loc->stairsAvailable) << "\n";
        sb << "  - Lift to floors: " << flagLabel(loc->liftAvailable) << "\n";
    };
    appendBuildingNote(startLoc, "Start");
    appendBuildingNote(destLoc, "Destination");
    return sb.str();
}

Route RouteFinder::findFewestStopsRoute(const std::string& startId,
                                        const std::string& destId,
                                        StepFreePolicy policy,
                                        std::vector<BfsStep>* outTrace) const {
    if (outTrace) outTrace->clear();

    if (isBlank(startId) || isBlank(destId)) {
        return Route::noRoute(RouteStatus::INVALID_INPUT, policy,
                              "Start and destination location IDs must be provided.");
    }
    int startIdx = graph_.locationIndex(startId);
    if (startIdx < 0) {
        return Route::noRoute(RouteStatus::INVALID_INPUT, policy,
                              "Unknown start location: '" + startId + "'.");
    }
    int destIdx = graph_.locationIndex(destId);
    if (destIdx < 0) {
        return Route::noRoute(RouteStatus::INVALID_INPUT, policy,
                              "Unknown destination location: '" + destId + "'.");
    }
    if (startIdx == destIdx) {
        return Route::sameLocation(startId, policy);
    }

    const int n = static_cast<int>(graph_.locationCount());
    std::vector<bool> visited(n, false);
    std::vector<int> prevNode(n, -1);
    std::vector<int> prevPathIdx(n, -1);

    dsa::Queue<int> q;
    visited[startIdx] = true;
    q.enqueue(startIdx);

    std::vector<std::string> visitedOrder;
    visitedOrder.push_back(startId);
    int stepCounter = 0;

    while (!q.empty()) {
        int u = q.dequeue();
        const std::string& uId = graph_.getLocationByIndex(u).id;

        BfsStep step;
        if (outTrace) {
            step.step = stepCounter++;
            step.currentNodeId = uId;
            step.visitedNodes = visitedOrder;
        }

        if (u == destIdx) {
            if (outTrace) {
                step.reachedDestination = true;
                for (int qIdx : q.snapshot()) {
                    step.queueContents.push_back(graph_.getLocationByIndex(qIdx).id);
                }
                outTrace->push_back(std::move(step));
            }

            DijkstraInternalResult res;
            res.found = true;
            std::vector<int> revNodes;
            std::vector<int> revPaths;
            int cur = destIdx;
            while (cur != startIdx) {
                revNodes.push_back(cur);
                revPaths.push_back(prevPathIdx[cur]);
                cur = prevNode[cur];
            }
            revNodes.push_back(startIdx);
            for (int i = static_cast<int>(revNodes.size()) - 1; i >= 0; --i) {
                res.locationIds.push_back(graph_.getLocationByIndex(revNodes[i]).id);
            }
            for (int i = static_cast<int>(revPaths.size()) - 1; i >= 0; --i) {
                const CampusPath& cp = graph_.getPathByIndex(revPaths[i]);
                res.paths.push_back(cp);
                res.totalDistance += cp.distanceMeters;
            }
            return buildFoundRoute(startId, destId, res, policy);
        }

        for (int edgeIdx : graph_.getEdgeIndices(u)) {
            const CampusPath& edge = graph_.getPathByIndex(edgeIdx);
            if (edge.isClosed) continue;
            if (!isEdgeEligible(edge, policy)) continue;

            std::string neighborId = edge.otherEnd(uId);
            if (neighborId.empty()) continue;
            int v = graph_.locationIndex(neighborId);
            if (v < 0 || visited[v]) continue;

            visited[v] = true;
            visitedOrder.push_back(neighborId);
            prevNode[v] = u;
            prevPathIdx[v] = edgeIdx;
            q.enqueue(v);

            if (outTrace) {
                step.newlyEnqueued.push_back(neighborId);
            }
        }

        if (outTrace) {
            step.visitedNodes = visitedOrder;
            for (int qIdx : q.snapshot()) {
                step.queueContents.push_back(graph_.getLocationByIndex(qIdx).id);
            }
            outTrace->push_back(std::move(step));
        }
    }

    return diagnoseFailure(startId, destId, policy);
}

std::string RouteFinder::generateComparisonAdvisory(const Route& shortest,
                                                    const Route& accessible) {
    std::ostringstream sb;
    if (shortest.isFound() && accessible.isFound()) {
        if (routesAreIdentical(shortest, accessible)) {
            sb << "Result: Both the shortest and accessible routes are IDENTICAL ("
               << static_cast<long long>(std::llround(shortest.totalDistanceMeters))
               << " m across " << shortest.segmentCount() << " segment(s)). "
               << "You can take the direct route with confidence.";
        } else {
            double diff = accessible.totalDistanceMeters - shortest.totalDistanceMeters;
            int extraMin = static_cast<int>(std::llround(diff / 70.0));
            sb << "Shortest: " << static_cast<long long>(std::llround(shortest.totalDistanceMeters))
               << " m (" << shortest.segmentCount() << " segs) vs Accessible: "
               << static_cast<long long>(std::llround(accessible.totalDistanceMeters))
               << " m (" << accessible.segmentCount() << " segs). ";
            if (diff > 0) {
                sb << "Accessible detour is +" << static_cast<long long>(std::llround(diff)) << " m";
                if (extraMin > 0) sb << " (~" << extraMin << " min extra)";
                sb << ". ";
            }
            if (shortest.stepFreeConfidence == StepFreeConfidence::NOT_STEP_FREE) {
                sb << "The shortest path contains stairs/steps; wheelchair/stroller users should take the Accessible Route.";
            } else {
                sb << "The accessible route avoids unverified segments for higher reliability.";
            }
        }
    } else {
        if (!shortest.isFound()) {
            sb << "Shortest route unavailable (" << toString(shortest.status) << "): " << shortest.explanation << " ";
        }
        if (!accessible.isFound()) {
            sb << "Accessible route unavailable (" << toString(accessible.status) << "): " << accessible.explanation;
        }
    }
    return sb.str();
}

RouteComparison RouteFinder::compareRoutes(const std::string& startId,
                                           const std::string& destId,
                                           StepFreePolicy accessiblePolicy) const {
    RouteComparison comp;
    comp.shortest = findRoute(startId, destId, StepFreePolicy::NONE);
    comp.accessible = findRoute(startId, destId, accessiblePolicy);
    comp.fewestStops = findFewestStopsRoute(startId, destId, StepFreePolicy::NONE);
    comp.identicalShortestAndAccessible = routesAreIdentical(comp.shortest, comp.accessible);
    if (comp.shortest.isFound() && comp.accessible.isFound()) {
        comp.extraMeters = comp.accessible.totalDistanceMeters - comp.shortest.totalDistanceMeters;
        comp.extraMinutes = static_cast<int>(std::llround(comp.extraMeters / 70.0));
    }
    comp.advisory = generateComparisonAdvisory(comp.shortest, comp.accessible);
    return comp;
}

} // namespace routeadviser
