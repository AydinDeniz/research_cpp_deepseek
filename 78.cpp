#include <iostream>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <optional>
#include <cstring>

const size_t MAX_KEY_SIZE = 32;
const size_t MAX_VALUE_SIZE = 256;

struct Record {
    char key[MAX_KEY_SIZE];
    char value[MAX_VALUE_SIZE];
    bool active;

    Record() : active(false) {
        memset(key, 0, MAX_KEY_SIZE);
        memset(value, 0, MAX_VALUE_SIZE);
    }
    
    Record(const std::string& k, const std::string& v) : active(true) {
        strncpy(key, k.c_str(), MAX_KEY_SIZE-1);
        strncpy(value, v.c_str(), MAX_VALUE_SIZE-1);
        key[MAX_KEY_SIZE-1] = '\0';
        value[MAX_VALUE_SIZE-1] = '\0';
    }
};

class SimpleDB {
private:
    std::fstream file;
    std::unordered_map<std::string, std::streampos> index;
    std::vector<std::streampos> free_list;
    const std::string filename;

    void load_index() {
        Record record;
        std::streampos pos = 0;
        
        file.seekg(0, std::ios::beg);
        while (file.read(reinterpret_cast<char*>(&record), sizeof(Record))) {
            if (record.active) {
                index[record.key] = pos;
            } else {
                free_list.push_back(pos);
            }
            pos = file.tellg();
        }
    }

    std::streampos find_free_position() {
        if (!free_list.empty()) {
            auto pos = free_list.back();
            free_list.pop_back();
            return pos;
        }
        file.seekp(0, std::ios::end);
        return file.tellp();
    }

public:
    SimpleDB(const std::string& dbname) : filename(dbname) {
        file.open(filename, std::ios::binary | std::ios::in | std::ios::out);
        if (!file.is_open()) {
            file.open(filename, std::ios::binary | std::ios::out);
            file.close();
            file.open(filename, std::ios::binary | std::ios::in | std::ios::out);
        }
        load_index();
    }

    ~SimpleDB() {
        file.close();
    }

    bool insert(const std::string& key, const std::string& value) {
        if (key.empty() || key.size() >= MAX_KEY_SIZE || 
            value.size() >= MAX_VALUE_SIZE || index.count(key)) {
            return false;
        }

        Record record(key, value);
        auto pos = find_free_position();
        
        file.seekp(pos);
        file.write(reinterpret_cast<const char*>(&record), sizeof(Record));
        file.flush();

        index[key] = pos;
        return true;
    }

    bool update(const std::string& key, const std::string& value) {
        if (value.size() >= MAX_VALUE_SIZE) return false;
        
        auto it = index.find(key);
        if (it == index.end()) return false;

        Record record;
        file.seekg(it->second);
        file.read(reinterpret_cast<char*>(&record), sizeof(Record));
        
        strncpy(record.value, value.c_str(), MAX_VALUE_SIZE-1);
        record.value[MAX_VALUE_SIZE-1] = '\0';

        file.seekp(it->second);
        file.write(reinterpret_cast<const char*>(&record), sizeof(Record));
        file.flush();
        return true;
    }

    bool remove(const std::string& key) {
        auto it = index.find(key);
        if (it == index.end()) return false;

        Record record;
        file.seekg(it->second);
        file.read(reinterpret_cast<char*>(&record), sizeof(Record));
        
        record.active = false;
        file.seekp(it->second);
        file.write(reinterpret_cast<const char*>(&record), sizeof(Record));
        file.flush();

        index.erase(it);
        free_list.push_back(it->second);
        return true;
    }

    std::optional<std::string> lookup(const std::string& key) {
        auto it = index.find(key);
        if (it == index.end()) return std::nullopt;

        Record record;
        file.seekg(it->second);
        file.read(reinterpret_cast<char*>(&record), sizeof(Record));
        
        if (!record.active) {
            index.erase(it);
            return std::nullopt;
        }
        return std::string(record.value);
    }
};

int main() {
    SimpleDB db("mydb.dat");
    
    // Example usage
    db.insert("user1", "John Doe");
    db.insert("user2", "Jane Smith");
    
    if (auto value = db.lookup("user1")) {
        std::cout << "Found user1: " << *value << "\n";
    }
    
    db.update("user1", "Johnathan Doe");
    db.remove("user2");
    
    return 0;
}