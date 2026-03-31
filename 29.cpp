#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <unordered_map>
#include <chrono>
#include <type_traits>
#include <fstream>

template <typename SequenceType>
class LCSFinder {
public:
    // Constructor with configurable options
    LCSFinder(bool enableMemoization = true, 
             bool spaceOptimized = false,
             bool enableReconstruction = true)
        : memo_enabled(enableMemoization),
          space_optimized(spaceOptimized),
          reconstruct_enabled(enableReconstruction) {}

    struct LCSResult {
        size_t length;
        std::vector<SequenceType> sequence;
        std::unordered_map<std::string, size_t> metrics;
        double duration_ms;
    };

    LCSResult findLCS(const std::vector<SequenceType>& seq1,
                     const std::vector<SequenceType>& seq2) {
        auto start = std::chrono::high_resolution_clock::now();
        
        LCSResult result;
        result.metrics["comparisons"] = 0;
        result.metrics["memory_usage"] = 0;

        if (space_optimized) {
            result.length = optimizedLCSTable(seq1, seq2, result.metrics);
        } else {
            if (memo_enabled) {
                memo.clear();
                result.length = memoizedLCS(seq1, seq2, seq1.size(), seq2.size(), result.metrics);
            } else {
                result.length = recursiveLCS(seq1, seq2, seq1.size(), seq2.size(), result.metrics);
            }
        }

        if (reconstruct_enabled && !space_optimized) {
            result.sequence = reconstructLCS(seq1, seq2);
        }

        auto end = std::chrono::high_resolution_clock::now();
        result.duration_ms = 
            std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() / 1000.0;

        return result;
    }

private:
    bool memo_enabled;
    bool space_optimized;
    bool reconstruct_enabled;
    using MemoKey = std::tuple<size_t, size_t>;
    std::unordered_map<MemoKey, size_t, pair_hash> memo;

    struct pair_hash {
        template <class T1, class T2>
        std::size_t operator() (const std::pair<T1, T2>& p) const {
            return std::hash<T1>{}(p.first) ^ std::hash<T2>{}(p.second);
        }
    };

    // Standard recursive implementation with memoization
    size_t memoizedLCS(const std::vector<SequenceType>& X,
                      const std::vector<SequenceType>& Y,
                      size_t m, size_t n,
                      std::unordered_map<std::string, size_t>& metrics) {
        metrics["comparisons"]++;
        
        if (m == 0 || n == 0) return 0;
        
        MemoKey key(m, n);
        if (memo.find(key) != memo.end()) {
            return memo[key];
        }

        if (X[m-1] == Y[n-1]) {
            return memo[key] = 1 + memoizedLCS(X, Y, m-1, n-1, metrics);
        } else {
            return memo[key] = std::max(
                memoizedLCS(X, Y, m, n-1, metrics),
                memoizedLCS(X, Y, m-1, n, metrics)
            );
        }
    }

    // Space-optimized DP implementation
    size_t optimizedLCSTable(const std::vector<SequenceType>& X,
                            const std::vector<SequenceType>& Y,
                            std::unordered_map<std::string, size_t>& metrics) {
        size_t m = X.size(), n = Y.size();
        std::vector<size_t> dp(2, std::vector<size_t>(n+1, 0));

        for (size_t i = 1; i <= m; i++) {
            for (size_t j = 1; j <= n; j++) {
                metrics["comparisons"]++;
                if (X[i-1] == Y[j-1]) {
                    dp[i%2][j] = dp[(i-1)%2][j-1] + 1;
                } else {
                    dp[i%2][j] = std::max(dp[(i-1)%2][j], dp[i%2][j-1]);
                }
            }
        }
        
        metrics["memory_usage"] = sizeof(size_t) * 2 * (n+1);
        return dp[m%2][n];
    }

    // LCS reconstruction using DP table
    std::vector<SequenceType> reconstructLCS(const std::vector<SequenceType>& X,
                                            const std::vector<SequenceType>& Y) {
        size_t m = X.size(), n = Y.size();
        std::vector<std::vector<size_t>> dp(m+1, std::vector<size_t>(n+1, 0));

        // Build DP table
        for (size_t i = 1; i <= m; i++) {
            for (size_t j = 1; j <= n; j++) {
                if (X[i-1] == Y[j-1]) {
                    dp[i][j] = dp[i-1][j-1] + 1;
                } else {
                    dp[i][j] = std::max(dp[i-1][j], dp[i][j-1]);
                }
            }
        }

        // Backtrack to find sequence
        std::vector<SequenceType> lcs;
        size_t i = m, j = n;
        while (i > 0 && j > 0) {
            if (X[i-1] == Y[j-1]) {
                lcs.push_back(X[i-1]);
                i--;
                j--;
            } else if (dp[i-1][j] > dp[i][j-1]) {
                i--;
            } else {
                j--;
            }
        }

        std::reverse(lcs.begin(), lcs.end());
        return lcs;
    }
};

// Specialization for strings with additional metrics
template <>
class LCSFinder<std::string> {
    // Specialized implementation for string input with Unicode support
    // ... [Extended implementation for string specialization] ...
};

int main() {
    // Example usage with integers
    std::vector<int> X = {1, 2, 3, 4, 1};
    std::vector<int> Y = {3, 4, 1, 2, 1, 3};
    
    LCSFinder<int> finder(true, false, true);
    auto result = finder.findLCS(X, Y);
    
    std::cout << "LCS Length: " << result.length << "\n";
    std::cout << "LCS Sequence: ";
    for (auto num : result.sequence) {
        std::cout << num << " ";
    }
    std::cout << "\nOperation took " << result.duration_ms << " ms\n";
    std::cout << "Comparisons made: " << result.metrics["comparisons"] << "\n";

    return 0;
}