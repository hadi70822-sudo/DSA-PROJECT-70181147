#include "ProductHashTable.h"

ProductHashTable::ProductHashTable() {
    size = 0;
    for (int i = 0; i < TABLE_SIZE; i++) {
        buckets[i] = nullptr;
    }
}

ProductHashTable::~ProductHashTable() {
    clear();
}

int ProductHashTable::hashFunction(int key) const {
    if (key < 0) {
        key = -key;
    }
    return key % TABLE_SIZE;
}

bool ProductHashTable::insert(int productId, int inventoryIndex) {
    if (productId <= 0 || findIndex(productId) != -1) {
        return false;
    }
    int bucket = hashFunction(productId);
    HashNode* node = new HashNode();
    node->productId = productId;
    node->inventoryIndex = inventoryIndex;
    node->next = buckets[bucket];
    buckets[bucket] = node;
    size++;
    return true;
}

int ProductHashTable::findIndex(int productId) const {
    if (productId <= 0) {
        return -1;
    }
    int bucket = hashFunction(productId);
    HashNode* curr = buckets[bucket];
    while (curr != nullptr) {
        if (curr->productId == productId) {
            return curr->inventoryIndex;
        }
        curr = curr->next;
    }
    return -1;
}

bool ProductHashTable::remove(int productId) {
    if (productId <= 0) {
        return false;
    }
    int bucket = hashFunction(productId);
    HashNode* curr = buckets[bucket];
    HashNode* prev = nullptr;

    while (curr != nullptr) {
        if (curr->productId == productId) {
            if (prev == nullptr) {
                buckets[bucket] = curr->next;
            } else {
                prev->next = curr->next;
            }
            delete curr;
            size--;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

void ProductHashTable::clear() {
    for (int i = 0; i < TABLE_SIZE; i++) {
        HashNode* curr = buckets[i];
        while (curr != nullptr) {
            HashNode* nextNode = curr->next;
            delete curr;
            curr = nextNode;
        }
        buckets[i] = nullptr;
    }
    size = 0;
}

int ProductHashTable::getSize() const {
    return size;
}

int ProductHashTable::getBucketCount() const {
    return TABLE_SIZE;
}

int ProductHashTable::getBucketChainLength(int bucketIdx) const {
    if (bucketIdx < 0 || bucketIdx >= TABLE_SIZE) {
        return 0;
    }
    int len = 0;
    HashNode* curr = buckets[bucketIdx];
    while (curr != nullptr) {
        len++;
        curr = curr->next;
    }
    return len;
}
