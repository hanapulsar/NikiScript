#pragma once
#include <string>
#include <vector>
#include "Value.h"

struct VarEntry {
    int id;
    std::string name;
    bool declared;
    bool initialized;
    Value value;
};

class IdentifierHashTable {
private:
    struct Node {
        int entryIndex;
        Node* next;
        Node(int idx, Node* nxt = nullptr) : entryIndex(idx), next(nxt) {}
    };

    static const int TABLE_SIZE = 31;
    Node* buckets[TABLE_SIZE];
    std::vector<VarEntry> entries;

    int hashFunc(const std::string& key) const;

public:
    IdentifierHashTable();
    ~IdentifierHashTable();

    IdentifierHashTable(const IdentifierHashTable&) = delete;
    IdentifierHashTable& operator=(const IdentifierHashTable&) = delete;

    void clear();

    int find(const std::string& name) const;

    int insertOrGet(const std::string& name);

    VarEntry& getByIndex(int idx);
    const VarEntry& getByIndex(int idx) const;

    int count() const { return static_cast<int>(entries.size()); }

    void printTable() const;
};