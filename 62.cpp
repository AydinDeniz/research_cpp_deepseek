#include <sqlite3.h>
#include <memory>
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>

class SQLiteException : public std::runtime_error {
public:
    SQLiteException(const std::string& msg, int errcode = SQLITE_ERROR) 
        : std::runtime_error(msg + " (" + std::to_string(errcode) + ")"),
          error_code(errcode) {}
    
    const int error_code;
};

class Database {
public:
    explicit Database(const std::string& filename) {
        if (sqlite3_open(filename.c_str(), &db) != SQLITE_OK) {
            throw SQLiteException("Failed to open database", sqlite3_errcode(db));
        }
    }

    ~Database() {
        sqlite3_close(db);
    }

    void execute(const std::string& sql) {
        char* errmsg = nullptr;
        if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &errmsg) != SQLITE_OK) {
            std::string err(errmsg);
            sqlite3_free(errmsg);
            throw SQLiteException("SQL error: " + err);
        }
    }

    class Statement {
    public:
        Statement(sqlite3* db, const std::string& sql) : db(db) {
            if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
                throw SQLiteException("Prepare failed: " + get_error(), sqlite3_errcode(db));
            }
        }

        ~Statement() {
            sqlite3_finalize(stmt);
        }

        template<typename T>
        void bind(int idx, const T& value) {
            if constexpr (std::is_integral_v<T>) {
                check(sqlite3_bind_int64(stmt, idx, value));
            } else if constexpr (std::is_floating_point_v<T>) {
                check(sqlite3_bind_double(stmt, idx, value));
            } else if constexpr (std::is_same_v<T, std::string>) {
                check(sqlite3_bind_text(stmt, idx, value.c_str(), -1, SQLITE_TRANSIENT));
            } else {
                static_assert(sizeof(T) == 0, "Unsupported bind type");
            }
        }

        bool step() {
            int rc = sqlite3_step(stmt);
            if (rc == SQLITE_ROW) return true;
            if (rc == SQLITE_DONE) return false;
            throw SQLiteException("Step failed: " + get_error(), rc);
        }

        template<typename T>
        T get(int col) {
            if constexpr (std::is_integral_v<T>) {
                return static_cast<T>(sqlite3_column_int64(stmt, col));
            } else if constexpr (std::is_floating_point_v<T>) {
                return static_cast<T>(sqlite3_column_double(stmt, col));
            } else if constexpr (std::is_same_v<T, std::string>) {
                return reinterpret_cast<const char*>(sqlite3_column_text(stmt, col));
            } else {
                static_assert(sizeof(T) == 0, "Unsupported get type");
            }
        }

        void reset() {
            sqlite3_reset(stmt);
            sqlite3_clear_bindings(stmt);
        }

    private:
        sqlite3* db;
        sqlite3_stmt* stmt;

        void check(int rc) {
            if (rc != SQLITE_OK) {
                throw SQLiteException("Bind failed: " + get_error(), rc);
            }
        }

        std::string get_error() const {
            return sqlite3_errmsg(db);
        }
    };

    std::unique_ptr<Statement> prepare(const std::string& sql) {
        return std::make_unique<Statement>(db, sql);
    }

    class Transaction {
    public:
        explicit Transaction(Database& db) : db(db), committed(false) {
            db.execute("BEGIN TRANSACTION");
        }

        ~Transaction() {
            if (!committed) {
                try { db.execute("ROLLBACK"); } catch (...) {}
            }
        }

        void commit() {
            db.execute("COMMIT");
            committed = true;
        }

    private:
        Database& db;
        bool committed;
    };

private:
    sqlite3* db;
};

// ORM Template
template<typename T>
class Repository {
public:
    explicit Repository(Database& db) : db(db) {
        create_table();
    }

    void create_table() {
        db.execute("CREATE TABLE IF NOT EXISTS " + T::table_name() + " (" + T::create_schema() + ")");
    }

    void insert(T& obj) {
        auto stmt = db.prepare("INSERT INTO " + T::table_name() + " " + T::insert_columns() + " VALUES " + T::insert_placeholders());
        obj.bind(*stmt);
        stmt->step();
        obj.id = sqlite3_last_insert_rowid(db);
    }

    std::optional<T> find(int64_t id) {
        auto stmt = db.prepare("SELECT * FROM " + T::table_name() + " WHERE id = ?");
        stmt->bind(1, id);
        if (stmt->step()) {
            return T::create(*stmt);
        }
        return std::nullopt;
    }

    void update(const T& obj) {
        auto stmt = db.prepare("UPDATE " + T::table_name() + " SET " + T::update_set() + " WHERE id = ?");
        obj.bind(*stmt);
        stmt->bind(T::bind_count() + 1, obj.id);
        stmt->step();
    }

    void remove(int64_t id) {
        auto stmt = db.prepare("DELETE FROM " + T::table_name() + " WHERE id = ?");
        stmt->bind(1, id);
        stmt->step();
    }

private:
    Database& db;
};

// Example User Model
class User {
public:
    int64_t id = 0;
    std::string name;
    int age;
    std::string email;

    static std::string table_name() { return "users"; }
    
    static std::string create_schema() {
        return R"(
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL,
            age INTEGER,
            email TEXT UNIQUE
        )";
    }

    static std::string insert_columns() { return "(name, age, email)"; }
    static std::string insert_placeholders() { return "(?, ?, ?)"; }
    static std::string update_set() { return "name = ?, age = ?, email = ?"; }
    static int bind_count() { return 3; }

    void bind(Database::Statement& stmt) const {
        stmt.bind(1, name);
        stmt.bind(2, age);
        stmt.bind(3, email);
    }

    static User create(Database::Statement& stmt) {
        User user;
        user.id = stmt.get<int64_t>(0);
        user.name = stmt.get<std::string>(1);
        user.age = stmt.get<int>(2);
        user.email = stmt.get<std::string>(3);
        return user;
    }
};

int main() {
    try {
        Database db("test.db");
        Repository<User> userRepo(db);

        // Transaction example
        {
            Database::Transaction transaction(db);
            
            User newUser;
            newUser.name = "Alice";
            newUser.age = 30;
            newUser.email = "alice@example.com";
            userRepo.insert(newUser);

            transaction.commit();
        }

        // Query example
        if (auto user = userRepo.find(1)) {
            std::cout << "Found user: " << user->name << "\n";
            user->age = 31;
            userRepo.update(*user);
        }

    } catch (const SQLiteException& e) {
        std::cerr << "SQL Error: " << e.what() << "\n";
    }
}