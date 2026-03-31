#include <iostream>
#include <fstream>
#include <vector>
#include <unordered_map>
#include <typeindex>
#include <memory>
#include <cstring>

// -------------------- Serialization Framework --------------------
class Serializer;

class Serializable {
public:
    virtual void serialize(Serializer& ser) = 0;
    virtual void deserialize(Serializer& ser) = 0;
    virtual uint32_t getVersion() const = 0;
    virtual ~Serializable() = default;
};

class Serializer {
public:
    enum Mode { Serialize, Deserialize };

    Serializer(std::iostream& stream, Mode mode) 
        : stream(stream), mode(mode) {}

    template<typename T>
    void process(T& value) {
        if (mode == Serialize) {
            stream.write(reinterpret_cast<const char*>(&value), sizeof(T));
        } else {
            stream.read(reinterpret_cast<char*>(&value), sizeof(T));
        }
    }

    void process(std::string& str) {
        if (mode == Serialize) {
            uint32_t len = static_cast<uint32_t>(str.size());
            process(len);
            stream.write(str.data(), len);
        } else {
            uint32_t len;
            process(len);
            str.resize(len);
            stream.read(str.data(), len);
        }
    }

    template<typename T>
    void processObject(T*& obj) {
        if (mode == Serialize) {
            // Store type information
            auto typeIndex = std::type_index(typeid(*obj));
            std::string typeName = typeid(*obj).name();
            process(typeName);
            process(obj->getVersion());
            
            // Store object ID
            uint64_t id = reinterpret_cast<uint64_t>(obj);
            process(id);
            
            // Check if already serialized
            if (serializedObjects.count(id) == 0) {
                serializedObjects.insert(id);
                obj->serialize(*this);
            }
        } else {
            // Read type information
            std::string typeName;
            uint32_t version;
            process(typeName);
            process(version);
            
            // Create object instance
            auto it = factories.find(typeName);
            if (it == factories.end()) {
                throw std::runtime_error("Unknown type: " + typeName);
            }
            
            obj = static_cast<T*>(it->second(version));
            obj->deserialize(*this);
        }
    }

    template<typename T>
    void registerFactory(const std::string& typeName, 
                        T* (*factory)(uint32_t version)) {
        factories[typeName] = reinterpret_cast<void* (*)(uint32_t)>(factory);
    }

private:
    std::iostream& stream;
    Mode mode;
    std::unordered_map<uint64_t, bool> serializedObjects;
    std::unordered_map<std::string, void* (*)(uint32_t)> factories;
};

// -------------------- Versioned Class Example --------------------
class Person : public Serializable {
public:
    std::string name;
    int age;
    Person* spouse = nullptr;

    // Version 1: Initial version
    // Version 2: Added spouse field
    uint32_t getVersion() const override { return 2; }

    void serialize(Serializer& ser) override {
        ser.process(name);
        ser.process(age);
        ser.processObject(spouse);
    }

    void deserialize(Serializer& ser) override {
        ser.process(name);
        ser.process(age);
        if (getVersion() >= 2) {
            ser.processObject(spouse);
        }
    }

    static Serializable* factory(uint32_t version) {
        Person* p = new Person();
        p->version = version;
        return p;
    }

private:
    uint32_t version = 1;
};

// -------------------- File Format Structure --------------------
#pragma pack(push, 1)
struct FileHeader {
    char magic[4] = {'B','I','N','S'};
    uint16_t formatVersion = 1;
    uint64_t metadataOffset;
    uint64_t dataOffset;
};
#pragma pack(pop)

class BinaryArchive {
public:
    void save(const std::string& filename, Serializable* root) {
        std::fstream file(filename, std::ios::out | std::ios::binary);
        
        // Write temporary header
        FileHeader header;
        file.write(reinterpret_cast<char*>(&header), sizeof(FileHeader));

        // Serialize data
        Serializer ser(file, Serializer::Serialize);
        ser.registerFactory(typeid(Person).name(), Person::factory);
        ser.processObject(root);

        // Write metadata
        header.metadataOffset = file.tellp();
        // (Metadata serialization implementation omitted for brevity)
        
        // Update header and close
        header.dataOffset = sizeof(FileHeader);
        file.seekp(0);
        file.write(reinterpret_cast<char*>(&header), sizeof(FileHeader));
    }

    Serializable* load(const std::string& filename) {
        std::fstream file(filename, std::ios::in | std::ios::binary);
        
        // Read header
        FileHeader header;
        file.read(reinterpret_cast<char*>(&header), sizeof(FileHeader));
        
        if (memcmp(header.magic, "BINS", 4) != 0) {
            throw std::runtime_error("Invalid file format");
        }

        // Load metadata
        file.seekg(header.metadataOffset);
        // (Metadata deserialization implementation omitted for brevity)

        // Deserialize data
        file.seekg(header.dataOffset);
        Serializer ser(file, Serializer::Deserialize);
        ser.registerFactory(typeid(Person).name(), Person::factory);
        
        Serializable* obj = nullptr;
        ser.processObject(obj);
        return obj;
    }
};

// -------------------- Usage Example --------------------
int main() {
    BinaryArchive archive;
    
    // Create object graph
    Person* alice = new Person();
    alice->name = "Alice";
    alice->age = 30;
    
    Person* bob = new Person();
    bob->name = "Bob";
    bob->age = 32;
    bob->spouse = alice;
    alice->spouse = bob;

    // Save to file
    archive.save("test.bin", bob);

    // Load from file
    Serializable* loaded = archive.load("test.bin");
    Person* loadedBob = dynamic_cast<Person*>(loaded);
    
    if (loadedBob && loadedBob->spouse) {
        std::cout << "Loaded: " << loadedBob->name 
                  << " (spouse: " << loadedBob->spouse->name << ")\n";
    }

    delete alice;
    delete bob;
    delete loadedBob;
    
    return 0;
}