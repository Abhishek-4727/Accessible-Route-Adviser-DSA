#pragma once

#include <cctype>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace dsa {

/**
 * Custom Trie (Prefix Tree) for building search autocomplete (no STL map/set).
 * Insert: O(L), Prefix search: O(L + K) where L = query length, K = matched results.
 */
class Trie {
public:
    struct ChildEdge {
        char ch;
        int nodeIdx;
    };

    struct Node {
        std::vector<ChildEdge> children; // kept sorted by ch for deterministic traversal
        std::vector<std::string> locationIds; // non-empty if word ends here
        bool isTerminal = false;
    };

    struct TraversalStep {
        int step;
        int nodeIdx;
        std::string prefixSoFar;
        char character;
        bool matched;
        std::vector<char> availableChildren;
        std::vector<std::string> matchesAtOrBelow;
    };

    Trie() {
        nodes_.emplace_back(); // root at index 0
    }

    void clear() {
        nodes_.clear();
        nodes_.emplace_back();
    }

    /** Inserts a searchable key (e.g. building name, token, or ID) mapped to locationId. */
    void insert(const std::string& rawKey, const std::string& locationId) {
        std::string key = normalize(rawKey);
        if (key.empty()) return;

        int curr = 0;
        for (char c : key) {
            int nextIdx = findChild(curr, c);
            if (nextIdx == -1) {
                nextIdx = static_cast<int>(nodes_.size());
                nodes_.emplace_back();
                insertChildSorted(curr, c, nextIdx);
            }
            curr = nextIdx;
        }
        nodes_[curr].isTerminal = true;
        addUniqueId(nodes_[curr].locationIds, locationId);
    }

    /** Convenience: indexes full name, ID, and individual words from name. */
    void insertLocation(const std::string& locationId, const std::string& name) {
        insert(name, locationId);
        insert(locationId, locationId);

        // Also index individual alphanumeric tokens for intuitive search (e.g. "canteen", "hostel", "aiml")
        std::string token;
        for (unsigned char uc : name) {
            if (std::isalnum(uc)) {
                token.push_back(static_cast<char>(std::tolower(uc)));
            } else if (!token.empty()) {
                insert(token, locationId);
                token.clear();
            }
        }
        if (!token.empty()) {
            insert(token, locationId);
        }
    }

    /** Returns unique location IDs matching the given prefix. */
    std::vector<std::string> searchPrefix(const std::string& rawPrefix) const {
        std::vector<std::string> results;
        std::string prefix = normalize(rawPrefix);
        if (prefix.empty()) return results;

        int curr = 0;
        for (char c : prefix) {
            int nextIdx = findChild(curr, c);
            if (nextIdx == -1) {
                return results; // prefix not found
            }
            curr = nextIdx;
        }

        collectLocationIds(curr, results);
        return results;
    }

    /** Traces Trie traversal step-by-step for the DS Visualizer. */
    std::vector<TraversalStep> tracePrefix(const std::string& rawPrefix,
                                           std::vector<std::string>& outMatches) const {
        outMatches.clear();
        std::vector<TraversalStep> steps;
        std::string prefix = normalize(rawPrefix);

        int curr = 0;
        std::string built;
        int stepNum = 0;

        // Initial root state
        {
            TraversalStep s;
            s.step = stepNum++;
            s.nodeIdx = 0;
            s.prefixSoFar = "";
            s.character = '\0';
            s.matched = true;
            for (const auto& ce : nodes_[0].children) s.availableChildren.push_back(ce.ch);
            steps.push_back(std::move(s));
        }

        for (char c : prefix) {
            int nextIdx = findChild(curr, c);
            built.push_back(c);

            TraversalStep s;
            s.step = stepNum++;
            s.character = c;
            s.prefixSoFar = built;

            if (nextIdx == -1) {
                s.nodeIdx = curr;
                s.matched = false;
                for (const auto& ce : nodes_[curr].children) s.availableChildren.push_back(ce.ch);
                steps.push_back(std::move(s));
                return steps;
            }

            curr = nextIdx;
            s.nodeIdx = curr;
            s.matched = true;
            for (const auto& ce : nodes_[curr].children) s.availableChildren.push_back(ce.ch);
            collectLocationIds(curr, s.matchesAtOrBelow);
            steps.push_back(std::move(s));
        }

        if (!prefix.empty()) {
            collectLocationIds(curr, outMatches);
        }
        return steps;
    }

    std::size_t nodeCount() const { return nodes_.size(); }

private:
    std::vector<Node> nodes_;

    static std::string normalize(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for (unsigned char c : s) {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
        return out;
    }

    int findChild(int nodeIdx, char c) const {
        const auto& chList = nodes_[nodeIdx].children;
        for (const auto& edge : chList) {
            if (edge.ch == c) return edge.nodeIdx;
        }
        return -1;
    }

    void insertChildSorted(int nodeIdx, char c, int childNodeIdx) {
        auto& chList = nodes_[nodeIdx].children;
        std::size_t pos = 0;
        while (pos < chList.size() && chList[pos].ch < c) {
            ++pos;
        }
        chList.insert(chList.begin() + static_cast<std::ptrdiff_t>(pos), ChildEdge{c, childNodeIdx});
    }

    static void addUniqueId(std::vector<std::string>& vec, const std::string& id) {
        for (const auto& existing : vec) {
            if (existing == id) return;
        }
        vec.push_back(id);
    }

    void collectLocationIds(int nodeIdx, std::vector<std::string>& results) const {
        if (nodes_[nodeIdx].isTerminal) {
            for (const auto& id : nodes_[nodeIdx].locationIds) {
                addUniqueId(results, id);
            }
        }
        for (const auto& edge : nodes_[nodeIdx].children) {
            collectLocationIds(edge.nodeIdx, results);
        }
    }
};

} // namespace dsa
