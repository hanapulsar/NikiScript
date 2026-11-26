#include "HashTable.h"
#include <iostream>
#include <iomanip>

IdentifierHashTable::IdentifierHashTable() {
    for (int i = 0; i < TABLE_SIZE; ++i) {
        buckets[i] = nullptr;
    }
}

IdentifierHashTable::~IdentifierHashTable() {
    clear();
}

void IdentifierHashTable::clear() {
    for (int i = 0; i < TABLE_SIZE; ++i) {
        Node* current = buckets[i];
        while (current != nullptr) {
            Node* toDelete = current;
            current = current->next;
            delete toDelete;
        }
        buckets[i] = nullptr;
    }
    entries.clear();
}

// DJB2
int IdentifierHashTable::hashFunc(const std::string& key) const {
    unsigned int hash = 0;
    for (char c : key) {
        hash = hash * 31 + static_cast<unsigned char>(c);
    }
    return static_cast<int>(hash % TABLE_SIZE);
}

int IdentifierHashTable::find(const std::string& name) const {
    int index = hashFunc(name);
    Node* current = buckets[index];

    while (current != nullptr) {
        if (entries[current->entryIndex].name == name) {
            return current->entryIndex;
        }
        current = current->next;
    }
    return -1;
}

int IdentifierHashTable::insertOrGet(const std::string& name) {
    int existingIdx = find(name);
    if (existingIdx != -1) {
        return existingIdx;
    }

    int newId = static_cast<int>(entries.size());
    VarEntry newEntry;
    newEntry.id = newId;
    newEntry.name = name;
    newEntry.declared = false;
    newEntry.initialized = false;
    newEntry.value = 0;

    entries.push_back(newEntry);

    int h = hashFunc(name);
    
    Node* newNode = new Node(newId, buckets[h]);
    buckets[h] = newNode;

    return newId;
}

// без константности
VarEntry& IdentifierHashTable::getByIndex(int idx) {
    return entries.at(idx);
}

// константный
const VarEntry& IdentifierHashTable::getByIndex(int idx) const {
    return entries.at(idx);
}

void IdentifierHashTable::printTable() const {
    std::cout << "\n=== IDENTIFIER HASH TABLE ===\n";
    std::cout << std::left << std::setw(8) << "Bucket" << "Chain (ID: Name)\n";
    std::cout << "-----------------------------\n";
    
    for (int i = 0; i < TABLE_SIZE; ++i) {
        if (buckets[i] == nullptr) continue;
        
        std::cout << std::left << std::setw(8) << i;
        Node* current = buckets[i];
        while (current != nullptr) {
            std::cout << " -> [" << current->entryIndex << ": " 
                      << entries[current->entryIndex].name << "]";
            current = current->next;
        }
        std::cout << "\n";
    }
    std::cout << "=============================\n";
}
