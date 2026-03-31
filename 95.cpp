#include <iostream>
#include <string>
#include <vector>
#include <sqlite3.h>

class DatabaseConnector {
public:
    struct QueryResult {
        std::vector<std::vector<std::string>> rows;
        std::string error;
        bool success = false;
    };

    QueryResult execute(const std::string& db_path, 
                       const std::string& user,
                       const std::string& pass,
                       const std::string& query) {
        QueryResult result;
        sqlite3* db = nullptr;
        int rc = sqlite3_open(db_path.c_str(), &db);
        
        if (rc != SQLITE_OK) {
            result.error = "Database connection failed: " + std::string(sqlite3_errmsg(db));
            sqlite3_close(db);
            return result;
        }

        // In real implementation, verify credentials against database
        (void)user; (void)pass; // Suppress unused warnings

        sqlite3_stmt* stmt;
        rc = sqlite3_prepare_v2(db, query.c_str(), -1, &stmt, nullptr);
        
        if (rc != SQLITE_OK) {
            result.error = "Query preparation failed: " + std::string(sqlite3_errmsg(db));
            sqlite3_close(db);
            return result;
        }

        int cols = sqlite3_column_count(stmt);
        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
            std::vector<std::string> row;
            for (int i = 0; i < cols; i++) {
                const unsigned char* val = sqlite3_column_text(stmt, i);
                row.push_back(val ? std::string((char*)val) : "");
            }
            result.rows.push_back(row);
        }

        if (rc != SQLITE_DONE) {
            result.error = "Query execution failed: " + std::string(sqlite3_errmsg(db));
        } else {
            result.success = true;
        }

        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return result;
    }
};

// Example usage:
int main() {
    DatabaseConnector db;
    auto result = db.execute("test.db", "admin", "secret", 
                            "SELECT id, name FROM users WHERE active = 1");
    
    if (result.success) {
        for (auto& row : result.rows) {
            std::cout << "ID: " << row[0] << ", Name: " << row[1] << "\n";
        }
    } else {
        std::cerr << "Error: " << result.error << "\n";
    }
}