#include <vector>
#include <utility> // for pair

using namespace std;

class MatrixPaths {
public:
    vector<vector<pair<int, int>>> findAllPaths(int rows, int cols) {
        vector<vector<pair<int, int>>> result;
        vector<vector<bool>> visited(rows, vector<bool>(cols, false));
        vector<pair<int, int>> path;
        
        backtrack(0, 0, rows-1, cols-1, visited, path, result);
        return result;
    }

private:
    void backtrack(int row, int col, int targetRow, int targetCol,
                   vector<vector<bool>>& visited,
                   vector<pair<int, int>>& path,
                   vector<vector<pair<int, int>>>& result) {
        // Check boundaries and visitation status
        if (row < 0 || row >= visited.size() || 
            col < 0 || col >= visited[0].size() || 
            visited[row][col]) {
            return;
        }

        // Mark current cell and add to path
        visited[row][col] = true;
        path.emplace_back(row, col);

        // Check if reached target
        if (row == targetRow && col == targetCol) {
            result.push_back(path);
        } else {
            // Explore all four directions
            vector<pair<int, int>> directions = {{-1,0}, {1,0}, {0,-1}, {0,1}};
            for (auto& dir : directions) {
                backtrack(row + dir.first, col + dir.second,
                        targetRow, targetCol, visited, path, result);
            }
        }

        // Backtrack
        visited[row][col] = false;
        path.pop_back();
    }
};

// Example usage:
int main() {
    MatrixPaths solver;
    auto allPaths = solver.findAllPaths(3, 3);
    
    cout << "Number of unique paths: " << allPaths.size() << endl;
    for (auto& path : allPaths) {
        for (auto& p : path) {
            cout << "(" << p.first << "," << p.second << ") ";
        }
        cout << endl;
    }
    
    return 0;
}