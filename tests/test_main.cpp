#include "dsa/CampusGraph.hpp"
#include "dsa/HashTable.hpp"
#include "dsa/MinHeap.hpp"
#include "dsa/Queue.hpp"
#include "dsa/Stack.hpp"
#include "dsa/Trie.hpp"
#include "dsa/UnionFind.hpp"
#include "routeadviser/DataLoader.hpp"
#include "routeadviser/RouteFinder.hpp"

#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace routeadviser;

static int g_testsRun = 0;
static int g_testsFailed = 0;

#define ASSERT_TRUE(cond, msg)                                                                  \
    do {                                                                                        \
        ++g_testsRun;                                                                           \
        if (!(cond)) {                                                                          \
            ++g_testsFailed;                                                                    \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " - " << (msg) << "\n";   \
        }                                                                                       \
    } while (0)

#define ASSERT_EQ(actual, expected, msg)                                                        \
    do {                                                                                        \
        ++g_testsRun;                                                                           \
        if (!((actual) == (expected))) {                                                        \
            ++g_testsFailed;                                                                    \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " - " << (msg)             \
                      << " (expected: " << (expected) << ", actual: " << (actual) << ")\n";     \
        }                                                                                       \
    } while (0)

static void testHashTable() {
    dsa::HashTable<std::string, int> ht(4);
    ASSERT_TRUE(ht.empty(), "HashTable initially empty");

    for (int i = 0; i < 200; ++i) {
        ht.put("key_" + std::to_string(i), i * 10);
    }
    ASSERT_EQ(ht.size(), static_cast<std::size_t>(200), "HashTable size after 200 inserts");

    for (int i = 0; i < 200; ++i) {
        int* val = ht.get("key_" + std::to_string(i));
        ASSERT_TRUE(val != nullptr && *val == i * 10, "HashTable lookup after rehash");
    }

    ht.put("key_5", 999);
    ASSERT_EQ(*ht.get("key_5"), 999, "HashTable overwrite existing key");
    ASSERT_EQ(ht.size(), static_cast<std::size_t>(200), "HashTable size unchanged on overwrite");

    ASSERT_TRUE(ht.remove("key_5"), "HashTable remove existing key");
    ASSERT_TRUE(!ht.contains("key_5"), "HashTable removed key no longer present");
    ASSERT_TRUE(!ht.remove("nonexistent"), "HashTable remove missing key returns false");
}

static void testMinHeap() {
    dsa::MinHeap<int> heap;
    int vals[] = {42, 7, 19, 3, 99, 1, 15, 7};
    for (int v : vals) heap.push(v);

    ASSERT_EQ(heap.size(), static_cast<std::size_t>(8), "MinHeap size");
    ASSERT_EQ(heap.top(), 1, "MinHeap top is minimum");

    std::vector<int> popped;
    while (!heap.empty()) popped.push_back(heap.pop());

    std::vector<int> expected = {1, 3, 7, 7, 15, 19, 42, 99};
    ASSERT_TRUE(popped == expected, "MinHeap pops in sorted ascending order");

    bool threw = false;
    try {
        heap.pop();
    } catch (const std::out_of_range&) {
        threw = true;
    }
    ASSERT_TRUE(threw, "MinHeap pop on empty throws out_of_range");
}

static void testQueue() {
    dsa::Queue<std::string> q;
    q.enqueue("A");
    q.enqueue("B");
    q.enqueue("C");
    ASSERT_EQ(q.front(), std::string("A"), "Queue front");
    ASSERT_EQ(q.dequeue(), std::string("A"), "Queue FIFO first");
    q.enqueue("D");
    std::vector<std::string> snap = q.snapshot();
    ASSERT_TRUE((snap == std::vector<std::string>{"B", "C", "D"}), "Queue snapshot order");
    ASSERT_EQ(q.dequeue(), std::string("B"), "Queue FIFO second");
    ASSERT_EQ(q.dequeue(), std::string("C"), "Queue FIFO third");
    ASSERT_EQ(q.dequeue(), std::string("D"), "Queue FIFO fourth");
    ASSERT_TRUE(q.empty(), "Queue empty after dequeuing all");
}

static void testStack() {
    dsa::Stack<int> st;
    st.push(10);
    st.push(20);
    st.push(30);
    ASSERT_EQ(st.top(), 30, "Stack top");
    ASSERT_TRUE((st.snapshot() == std::vector<int>{10, 20, 30}), "Stack snapshot bottom->top");
    ASSERT_EQ(st.pop(), 30, "Stack LIFO 1");
    ASSERT_EQ(st.pop(), 20, "Stack LIFO 2");
    ASSERT_EQ(st.pop(), 10, "Stack LIFO 3");
    ASSERT_TRUE(st.empty(), "Stack empty");
}

static void testTrie() {
    dsa::Trie trie;
    trie.insertLocation("main_gate", "Main Gate");
    trie.insertLocation("main_canteen", "Main Canteen");
    trie.insertLocation("cse_dept", "CSE Department");
    trie.insertLocation("dth", "Digital Thinking Hub");

    auto mainMatches = trie.searchPrefix("ma");
    ASSERT_EQ(mainMatches.size(), static_cast<std::size_t>(2), "Trie 'ma' matches 2 locations");

    auto dthMatches = trie.searchPrefix("dth");
    ASSERT_TRUE(dthMatches.size() == 1 && dthMatches[0] == "dth", "Trie ID lookup 'dth'");

    auto noneMatches = trie.searchPrefix("xyz");
    ASSERT_TRUE(noneMatches.empty(), "Trie unknown prefix empty");

    std::vector<std::string> outMatches;
    auto steps = trie.tracePrefix("cs", outMatches);
    ASSERT_TRUE(steps.size() == 3, "Trie tracePrefix('cs') has root + 2 char steps");
    ASSERT_TRUE(outMatches.size() == 1 && outMatches[0] == "cse_dept", "Trie trace finds cse_dept");
}

static void testUnionFind() {
    dsa::UnionFind uf(5);
    ASSERT_EQ(uf.componentCount(), static_cast<std::size_t>(5), "Initial 5 components");
    uf.unite(0, 1);
    uf.unite(1, 2);
    uf.unite(3, 4);
    ASSERT_EQ(uf.componentCount(), static_cast<std::size_t>(2), "2 components after unions");
    ASSERT_TRUE(uf.connected(0, 2), "0 and 2 connected");
    ASSERT_TRUE(!uf.connected(0, 4), "0 and 4 disconnected");

    std::vector<int> compOf;
    std::vector<std::vector<int>> groups;
    uf.getComponents(compOf, groups);
    ASSERT_EQ(groups.size(), static_cast<std::size_t>(2), "getComponents returns 2 groups");
}

static CampusGraph buildDeterministicTestGraph() {
    CampusGraph g;
    auto addL = [&](const std::string& id, const std::string& name) {
        CampusLocation l;
        l.id = id;
        l.name = name;
        l.type = LocationType::BUILDING;
        g.addLocation(l);
    };
    auto addP = [&](const std::string& id, const std::string& from, const std::string& to,
                    double dist, bool closed, StepFreeStatus sf) {
        CampusPath p;
        p.id = id;
        p.from = from;
        p.to = to;
        p.distanceMeters = dist;
        p.isClosed = closed;
        p.stepFree = sf;
        g.addPath(p);
    };

    addL("A", "Building A");
    addL("B", "Building B");
    addL("C", "Building C");
    addL("D", "Building D");
    addL("E", "Building E");
    addL("F", "Building F");
    addL("G", "Isolated Building");

    addP("p1", "A", "B", 100, false, StepFreeStatus::YES);
    addP("p2", "B", "C", 80, false, StepFreeStatus::YES);
    addP("p3", "A", "D", 150, false, StepFreeStatus::NO);
    addP("p4", "B", "E", 200, false, StepFreeStatus::UNKNOWN);
    addP("p5", "C", "F", 120, false, StepFreeStatus::YES);
    addP("p6", "D", "E", 90, false, StepFreeStatus::YES);
    addP("p7", "E", "F", 70, false, StepFreeStatus::YES);
    addP("p8", "A", "C", 250, true, StepFreeStatus::YES);  // closed
    addP("p9", "A", "E", 310, false, StepFreeStatus::YES); // direct step-free
    return g;
}

static void testRoutingAndTieBreaking() {
    CampusGraph g = buildDeterministicTestGraph();
    RouteFinder finder(g);

    // Shortest A -> F = A->B->C->F (300m)
    Route r1 = finder.findRoute("A", "F", StepFreePolicy::NONE);
    ASSERT_EQ(toString(r1.status), std::string("FOUND"), "A->F found");
    ASSERT_TRUE(std::fabs(r1.totalDistanceMeters - 300.0) < 1e-6, "A->F distance 300");
    ASSERT_TRUE((r1.orderedLocationIds == std::vector<std::string>{"A", "B", "C", "F"}), "A->F path");

    // AVOID_KNOWN_NO A->D avoids p3(NO), goes A->B->E->D = 390m
    Route r2 = finder.findRoute("A", "D", StepFreePolicy::AVOID_KNOWN_NO);
    ASSERT_EQ(toString(r2.status), std::string("FOUND"), "A->D accessible found");
    ASSERT_TRUE(std::fabs(r2.totalDistanceMeters - 390.0) < 1e-6, "A->D accessible distance 390");

    // CONFIRMED_ONLY A->E avoids B->E (UNKNOWN), uses A->E direct (310m)
    Route r3 = finder.findRoute("A", "E", StepFreePolicy::CONFIRMED_ONLY);
    ASSERT_EQ(toString(r3.status), std::string("FOUND"), "A->E confirmed found");
    ASSERT_TRUE(std::fabs(r3.totalDistanceMeters - 310.0) < 1e-6, "A->E confirmed distance 310");
    ASSERT_EQ(toString(r3.stepFreeConfidence), std::string("CONFIRMED_STEP_FREE"), "A->E confidence");

    // Isolated node -> NO_CONNECTION
    Route r4 = finder.findRoute("A", "G", StepFreePolicy::NONE);
    ASSERT_EQ(toString(r4.status), std::string("NO_CONNECTION"), "A->G NO_CONNECTION");

    // Invalid inputs
    ASSERT_EQ(toString(finder.findRoute("", "A", StepFreePolicy::NONE).status),
              std::string("INVALID_INPUT"), "Empty start INVALID_INPUT");
    ASSERT_EQ(toString(finder.findRoute("A", "MISSING", StepFreePolicy::NONE).status),
              std::string("INVALID_INPUT"), "Missing dest INVALID_INPUT");

    // Same start/dest
    Route same = finder.findRoute("A", "A", StepFreePolicy::NONE);
    ASSERT_EQ(toString(same.status), std::string("FOUND"), "Same node FOUND");
    ASSERT_EQ(same.segmentCount(), 0, "Same node 0 segments");

    // BFS fewest stops: A->E via p9 (1 stop, 310m) vs Dijkstra AVOID_KNOWN_NO (2 stops, 300m)
    std::vector<BfsStep> bfsTrace;
    Route bfsAE = finder.findFewestStopsRoute("A", "E", StepFreePolicy::NONE, &bfsTrace);
    ASSERT_EQ(toString(bfsAE.status), std::string("FOUND"), "BFS A->E found");
    ASSERT_EQ(bfsAE.segmentCount(), 1, "BFS A->E takes 1 stop (p9)");
    ASSERT_TRUE(!bfsTrace.empty() && bfsTrace.back().reachedDestination, "BFS trace reaches dest");

    // Tie-breaking test: equal distance -> fewer segments -> lexicographical path IDs
    CampusGraph tg;
    for (const char* id : {"S", "M1", "M2", "T"}) {
        CampusLocation l;
        l.id = id;
        l.name = id;
        tg.addLocation(l);
    }
    // Route 1: S -> M1 -> T (100 + 100 = 200m, 2 segs)
    // Route 2: S -> T (200m, 1 seg) -> should win on fewer segments
    tg.addPath({"p_a", "S", "M1", 100, false, StepFreeStatus::YES});
    tg.addPath({"p_b", "M1", "T", 100, false, StepFreeStatus::YES});
    tg.addPath({"p_z", "S", "T", 200, false, StepFreeStatus::YES});
    RouteFinder tf(tg);
    Route tr = tf.findRoute("S", "T", StepFreePolicy::NONE);
    ASSERT_EQ(tr.segmentCount(), 1, "Tie-breaking prefers fewer segments");
    ASSERT_EQ(tr.orderedPaths[0].id, std::string("p_z"), "Tie-breaking picks 1-segment path");

    // Equal distance AND equal segments -> lexicographical path IDs
    CampusGraph tg2;
    for (const char* id : {"S", "X", "Y", "T"}) {
        CampusLocation l;
        l.id = id;
        l.name = id;
        tg2.addLocation(l);
    }
    tg2.addPath({"p_02", "S", "X", 100, false, StepFreeStatus::YES});
    tg2.addPath({"p_03", "X", "T", 100, false, StepFreeStatus::YES});
    tg2.addPath({"p_01", "S", "Y", 100, false, StepFreeStatus::YES});
    tg2.addPath({"p_04", "Y", "T", 100, false, StepFreeStatus::YES});
    RouteFinder tf2(tg2);
    Route tr2 = tf2.findRoute("S", "T", StepFreePolicy::NONE);
    ASSERT_EQ(tr2.orderedPaths[0].id, std::string("p_01"), "Tie-breaking picks lexicographically smaller path ID");
}

static void testCampusDataClosuresUndoAndJavaAllPairs() {
    CampusGraph graph;
    std::string err;
    bool loaded = DataLoader::loadFromFile("data/campus-data.json", graph, err);
    ASSERT_TRUE(loaded, "Load data/campus-data.json: " + err);
    ASSERT_EQ(graph.locationCount(), static_cast<std::size_t>(24), "24 locations loaded");
    ASSERT_EQ(graph.pathCount(), static_cast<std::size_t>(34), "34 paths loaded");

    // Connectivity initially: 2 components (23 connected + 1 demo_isolated)
    auto conn0 = graph.computeConnectivity();
    ASSERT_EQ(conn0.componentCount, 2, "Initial campus connectivity = 2 components");

    // Compare ALL 1,728 (24 x 24 x 3 policies) routes against Java reference
    RouteFinder finder(graph);
    std::ifstream tsv("tests/java_all_pairs.tsv");
    ASSERT_TRUE(tsv.is_open(), "Open tests/java_all_pairs.tsv");

    std::string line;
    int checked = 0;
    int mismatches = 0;
    while (std::getline(tsv, line)) {
        if (line.empty()) continue;
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string cell;
        while (std::getline(ss, cell, '\t')) cols.push_back(cell);
        if (cols.size() < 7) continue;
        std::string pathIdsCol = (cols.size() >= 8) ? cols[7] : "";

        const std::string& startId = cols[0];
        const std::string& destId = cols[1];
        StepFreePolicy policy = parseStepFreePolicy(cols[2]);
        const std::string& expectedStatus = cols[3];
        double expectedDist = std::stod(cols[4]);
        int expectedSegs = std::stoi(cols[5]);
        const std::string& expectedConf = cols[6];

        Route r = finder.findRoute(startId, destId, policy);
        std::string actualPathIds;
        for (std::size_t i = 0; i < r.orderedPaths.size(); ++i) {
            if (i > 0) actualPathIds += ",";
            actualPathIds += r.orderedPaths[i].id;
        }
        std::string actualConf = r.isFound() ? toString(r.stepFreeConfidence) : "NONE";

        bool ok = (toString(r.status) == expectedStatus) &&
                  (std::fabs(r.totalDistanceMeters - expectedDist) < 1e-6) &&
                  (r.segmentCount() == expectedSegs) &&
                  (actualConf == expectedConf) &&
                  (actualPathIds == pathIdsCol);

        if (!ok) {
            ++mismatches;
            if (mismatches <= 10) {
                std::cerr << "[MISMATCH] " << startId << " -> " << destId << " (" << cols[2] << "): "
                          << "expected [" << expectedStatus << ", " << expectedDist << "m, " << expectedSegs
                          << ", " << expectedConf << ", " << pathIdsCol << "] vs actual ["
                          << toString(r.status) << ", " << r.totalDistanceMeters << "m, " << r.segmentCount()
                          << ", " << actualConf << ", " << actualPathIds << "]\n";
            }
        }
        ++checked;
    }
    ASSERT_EQ(checked, 1728, "Checked all 1728 (24x24x3) pairs against Java");
    ASSERT_EQ(mismatches, 0, "Zero mismatches vs Java reference across all 1728 queries");

    // Test Dijkstra trace capture on CSE -> EEE (detour under AVOID_KNOWN_NO)
    std::vector<DijkstraStep> trace;
    Route detour = finder.findRoute("cse_dept", "eee_dept", StepFreePolicy::AVOID_KNOWN_NO, &trace);
    ASSERT_EQ(toString(detour.status), std::string("FOUND"), "CSE -> EEE accessible found");
    ASSERT_TRUE(!trace.empty() && trace.back().reachedDestination, "Dijkstra trace ends at destination");

    // Test path closures + UnionFind + Undo Stack
    // Main Gate connects via path_001 (to civil_dept) and path_032 (to ece_dept)
    ASSERT_TRUE(graph.togglePathClosed("path_001"), "Toggle path_001 closed");
    ASSERT_TRUE(graph.togglePathClosed("path_032"), "Toggle path_032 closed");
    ASSERT_EQ(graph.undoStack().size(), static_cast<std::size_t>(2), "Undo stack has 2 actions");

    auto connClosed = graph.computeConnectivity();
    ASSERT_EQ(connClosed.componentCount, 3, "Closing both Main Gate paths creates 3 components");

    Route blocked = finder.findRoute("main_gate", "civil_dept", StepFreePolicy::NONE);
    ASSERT_EQ(toString(blocked.status), std::string("BLOCKED_BY_CLOSURES"),
              "Main Gate -> Civil is BLOCKED_BY_CLOSURES when all incident paths closed");

    PathToggleAction restored;
    ASSERT_TRUE(graph.undoLastPathAction(&restored), "Undo 1 succeeds");
    ASSERT_EQ(restored.pathId, std::string("path_032"), "Undo 1 restores path_032");
    ASSERT_TRUE(graph.undoLastPathAction(&restored), "Undo 2 succeeds");
    ASSERT_EQ(restored.pathId, std::string("path_001"), "Undo 2 restores path_001");
    ASSERT_TRUE(graph.undoStack().empty(), "Undo stack empty after 2 undos");

    auto connRestored = graph.computeConnectivity();
    ASSERT_EQ(connRestored.componentCount, 2, "Connectivity restored to 2 components");
    Route restoredRoute = finder.findRoute("main_gate", "civil_dept", StepFreePolicy::NONE);
    ASSERT_EQ(toString(restoredRoute.status), std::string("FOUND"), "Main Gate -> Civil route restored");
    ASSERT_TRUE(std::fabs(restoredRoute.totalDistanceMeters - 50.0) < 1e-6, "Main Gate -> Civil 50m restored");
}

int main() {
    testHashTable();
    testMinHeap();
    testQueue();
    testStack();
    testTrie();
    testUnionFind();
    testRoutingAndTieBreaking();
    testCampusDataClosuresUndoAndJavaAllPairs();

    std::cout << "Tests run: " << g_testsRun << ", Failed: " << g_testsFailed << "\n";
    return g_testsFailed == 0 ? 0 : 1;
}
