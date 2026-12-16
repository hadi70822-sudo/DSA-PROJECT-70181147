#ifndef PRODUCT_HASH_TABLE_H
#define PRODUCT_HASH_TABLE_H
struct HashNode {
    int productId;
    int inventoryIndex;
    HashNode* next;
};


class ProductHashTable {
private:
    static const int TABLE_SIZE = 31; 
    HashNode* buckets[TABLE_SIZE];
    int size;

    int hashFunction(int key) const;

public:
    ProductHashTable();
    ~ProductHashTable();

    ProductHashTable(const ProductHashTable&) = delete;
    ProductHashTable& operator=(const ProductHashTable&) = delete;

    bool insert(int productId, int inventoryIndex);
    int findIndex(int productId) const;
    bool remove(int productId);
    void clear();
    int getSize() const;
    int getBucketCount() const;
    int getBucketChainLength(int bucketIdx) const;
};

#endif
