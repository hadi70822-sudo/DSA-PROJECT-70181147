#ifndef INVENTORY_H
#define INVENTORY_H

#include "Product.h"
#include "ProductHashTable.h"

// Manages registered products by value with hash-table ID lookup and stock reservations
class Inventory {
public:
    static const int MAX_PRODUCTS = 100;

private:
    Product products[MAX_PRODUCTS];
    ProductHashTable idIndex;
    int count;

    void rebuildHashIndex();

public:
    Inventory();
    Inventory(const Inventory& other);
    Inventory& operator=(const Inventory& other);

    bool hasProductId(int id) const;
    bool getProductById(int id, Product& outProduct) const;

    bool addProduct(const Product& product);
    bool collectProduct(int id, int qty);
    bool restockProduct(int id, int qty);

    bool reserveProduct(int id, int qty);
    bool releaseProduct(int id, int qty);
    bool pickupReservedProduct(int id, int qty);
    bool returnPickedProduct(int id, int qty);

    int getCount() const;
    int getMaxCapacity() const;
    int copyProductsToArray(Product outArray[], int maxLen) const;
    void displayAll() const;
};

#endif
