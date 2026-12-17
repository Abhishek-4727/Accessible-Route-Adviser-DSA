#pragma once

#include <cstddef>
#include <vector>

namespace dsa {

/**
 * Custom Disjoint-Set Union (Union-Find) with path compression and union by rank.
 * Amortized O(alpha(V)) per find/unite.
 */
class UnionFind {
public:
    explicit UnionFind(std::size_t n = 0) { reset(n); }

    void reset(std::size_t n) {
        parent_.resize(n);
        rank_.assign(n, 0);
        components_ = n;
        for (std::size_t i = 0; i < n; ++i) {
            parent_[i] = static_cast<int>(i);
        }
    }

    int find(int x) {
        if (parent_[x] != x) {
            parent_[x] = find(parent_[x]); // Path compression
        }
        return parent_[x];
    }

    bool unite(int a, int b) {
        int ra = find(a);
        int rb = find(b);
        if (ra == rb) return false;

        // Union by rank
        if (rank_[ra] < rank_[rb]) {
            parent_[ra] = rb;
        } else if (rank_[ra] > rank_[rb]) {
            parent_[rb] = ra;
        } else {
            parent_[rb] = ra;
            ++rank_[ra];
        }
        --components_;
        return true;
    }

    bool connected(int a, int b) {
        return find(a) == find(b);
    }

    std::size_t componentCount() const { return components_; }
    std::size_t size() const { return parent_.size(); }

    /**
     * Returns component index (0..K-1) for each vertex, and fills groups[compIdx]
     * with the vertex indices belonging to that component.
     */
    void getComponents(std::vector<int>& vertexComponent,
                       std::vector<std::vector<int>>& groups) {
        std::size_t n = parent_.size();
        vertexComponent.assign(n, -1);
        groups.clear();

        std::vector<int> rootToGroup(n, -1);
        for (std::size_t i = 0; i < n; ++i) {
            int r = find(static_cast<int>(i));
            if (rootToGroup[r] == -1) {
                rootToGroup[r] = static_cast<int>(groups.size());
                groups.emplace_back();
            }
            int g = rootToGroup[r];
            vertexComponent[i] = g;
            groups[g].push_back(static_cast<int>(i));
        }
    }

private:
    std::vector<int> parent_;
    std::vector<int> rank_;
    std::size_t components_ = 0;
};

} // namespace dsa
