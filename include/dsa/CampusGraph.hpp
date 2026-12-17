#pragma once

#include "dsa/HashTable.hpp"
#include "dsa/Stack.hpp"
#include "dsa/Trie.hpp"
#include "dsa/UnionFind.hpp"
#include "routeadviser/CampusModel.hpp"

#include <string>
#include <vector>

namespace routeadviser {

/**
 * Weighted undirected graph using an adjacency list, backed by custom
 * HashTable (O(1) lookup), Trie (autocomplete), Stack (undo), and UnionFind (connectivity).
 */
class CampusGraph {
public:
    struct ConnectivityResult {
        int componentCount = 0;
        std::vector<int> locationComponent;           // indexed by nodeIdx
        std::vector<std::vector<std::string>> groups; // location IDs per component
    };

    void clear() {
        locations_.clear();
        paths_.clear();
        adj_.clear();
        locationIndexMap_.clear();
        pathIndexMap_.clear();
        trie_.clear();
        undoStack_.clear();
        metadata_ = CampusMetadata{};
    }

    void setMetadata(const CampusMetadata& meta) { metadata_ = meta; }
    const CampusMetadata& metadata() const { return metadata_; }

    int addLocation(const CampusLocation& loc) {
        if (const int* existing = locationIndexMap_.get(loc.id)) {
            locations_[*existing] = loc;
            return *existing;
        }
        int idx = static_cast<int>(locations_.size());
        locations_.push_back(loc);
        adj_.emplace_back();
        locationIndexMap_.put(loc.id, idx);
        trie_.insertLocation(loc.id, loc.name);
        return idx;
    }

    int addPath(const CampusPath& path) {
        if (const int* existing = pathIndexMap_.get(path.id)) {
            paths_[*existing] = path;
            return *existing;
        }
        int idx = static_cast<int>(paths_.size());
        paths_.push_back(path);
        pathIndexMap_.put(path.id, idx);

        const int* u = locationIndexMap_.get(path.from);
        const int* v = locationIndexMap_.get(path.to);
        if (u && v) {
            adj_[*u].push_back(idx);
            if (*u != *v) {
                adj_[*v].push_back(idx);
            }
        }
        return idx;
    }

    bool hasLocation(const std::string& id) const {
        return locationIndexMap_.contains(id);
    }

    int locationIndex(const std::string& id) const {
        const int* idx = locationIndexMap_.get(id);
        return idx ? *idx : -1;
    }

    int pathIndex(const std::string& id) const {
        const int* idx = pathIndexMap_.get(id);
        return idx ? *idx : -1;
    }

    const CampusLocation* getLocation(const std::string& id) const {
        const int* idx = locationIndexMap_.get(id);
        return idx ? &locations_[*idx] : nullptr;
    }

    const CampusLocation& getLocationByIndex(int idx) const { return locations_[idx]; }

    const CampusPath* getPath(const std::string& id) const {
        const int* idx = pathIndexMap_.get(id);
        return idx ? &paths_[*idx] : nullptr;
    }

    CampusPath* getMutablePath(const std::string& id) {
        const int* idx = pathIndexMap_.get(id);
        return idx ? &paths_[*idx] : nullptr;
    }

    const CampusPath& getPathByIndex(int idx) const { return paths_[idx]; }

    const std::vector<int>& getEdgeIndices(int nodeIdx) const { return adj_[nodeIdx]; }

    const std::vector<CampusLocation>& allLocations() const { return locations_; }
    const std::vector<CampusPath>& allPaths() const { return paths_; }

    std::size_t locationCount() const { return locations_.size(); }
    std::size_t pathCount() const { return paths_.size(); }

    /** Autocomplete search using custom Trie. */
    std::vector<CampusLocation> searchLocations(const std::string& query) const {
        std::vector<std::string> ids = trie_.searchPrefix(query);
        std::vector<CampusLocation> out;
        out.reserve(ids.size());
        for (const auto& id : ids) {
            if (const CampusLocation* loc = getLocation(id)) {
                out.push_back(*loc);
            }
        }
        return out;
    }

    const dsa::Trie& trie() const { return trie_; }

    /** Toggles a path's closed status and records it on the Undo Stack. */
    bool togglePathClosed(const std::string& pathId, bool* outNewClosed = nullptr) {
        CampusPath* p = getMutablePath(pathId);
        if (!p) return false;
        bool prev = p->isClosed;
        bool next = !prev;
        p->isClosed = next;
        undoStack_.push(PathToggleAction{pathId, prev, next});
        if (outNewClosed) *outNewClosed = next;
        return true;
    }

    /** Sets a path's closed status explicitly; pushes to Undo Stack if changed. */
    bool setPathClosed(const std::string& pathId, bool closed) {
        CampusPath* p = getMutablePath(pathId);
        if (!p) return false;
        if (p->isClosed != closed) {
            undoStack_.push(PathToggleAction{pathId, p->isClosed, closed});
            p->isClosed = closed;
        }
        return true;
    }

    /** Undoes the most recent path close/reopen action from the Undo Stack. */
    bool undoLastPathAction(PathToggleAction* outRestored = nullptr) {
        if (undoStack_.empty()) return false;
        PathToggleAction action = undoStack_.pop();
        if (CampusPath* p = getMutablePath(action.pathId)) {
            p->isClosed = action.previousClosed;
        }
        if (outRestored) *outRestored = action;
        return true;
    }

    const dsa::Stack<PathToggleAction>& undoStack() const { return undoStack_; }

    /** Computes connected components over currently OPEN paths using Union-Find. */
    ConnectivityResult computeConnectivity() const {
        dsa::UnionFind uf(locations_.size());
        for (const auto& p : paths_) {
            if (p.isClosed) continue;
            int u = locationIndex(p.from);
            int v = locationIndex(p.to);
            if (u >= 0 && v >= 0) {
                uf.unite(u, v);
            }
        }

        ConnectivityResult res;
        std::vector<std::vector<int>> idxGroups;
        uf.getComponents(res.locationComponent, idxGroups);
        res.componentCount = static_cast<int>(idxGroups.size());
        res.groups.resize(idxGroups.size());
        for (std::size_t g = 0; g < idxGroups.size(); ++g) {
            for (int nodeIdx : idxGroups[g]) {
                res.groups[g].push_back(locations_[nodeIdx].id);
            }
        }
        return res;
    }

private:
    CampusMetadata metadata_;
    std::vector<CampusLocation> locations_;
    std::vector<CampusPath> paths_;
    std::vector<std::vector<int>> adj_; // adjacency list of path indices
    dsa::HashTable<std::string, int> locationIndexMap_;
    dsa::HashTable<std::string, int> pathIndexMap_;
    dsa::Trie trie_;
    dsa::Stack<PathToggleAction> undoStack_;
};

} // namespace routeadviser
