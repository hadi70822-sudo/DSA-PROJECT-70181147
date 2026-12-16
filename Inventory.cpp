#include "Inventory.h"
#include <iostream>

using namespace std;

Inventory::Inventory() {
    count = 0;
}

void Inventory::rebuildHashIndex() {
    idIndex.clear();
    for (int i = 0; i < count; i++) {
        idIndex.insert(products[i].getId(), i);
    }
}

Inventory::Inventory(const Inventory& other) {
    count = other.count;
    for (int i = 0; i < count; i++) {
        products[i] = other.products[i];
    }
    rebuildHashIndex();
}

Inventory& Inventory::operator=(const Inventory& other) {
    if (this == &other) {
        return *this;
    }
    count = other.count;
    for (int i = 0; i < count; i++) {
        products[i] = other.products[i];
    }
    rebuildHashIndex();
    return *this;
}

bool Inventory::hasProductId(int id) const {
    return idIndex.findIndex(id) != -1;
}

bool Inventory::getProductById(int id, Product& outProduct) const {
    int idx = idIndex.findIndex(id);
    if (idx < 0 || idx >= count) {
        return false;
    }
    outProduct = products[idx];
    return true;
}

bool Inventory::addProduct(const Product& product) {
    if (!product.isValid()) {
        cout << "Rejected from inventory: product '" << product.getName()
             << "' has an invalid ID." << endl;
        return false;
    }
    if (hasProductId(product.getId())) {
        cout << "Rejected from inventory: duplicate Product ID " << product.getId()
             << " for '" << product.getName() << "'." << endl;
        return false;
    }
    Position at = product.getPosition();
    if (at.row < 0 || at.row >= 6 || at.col < 0 || at.col >= 6) {   // warehouse is 6x6
        cout << "Rejected from inventory: position is outside the warehouse." << endl;
        return false;
    }
    for (int i = 0; i < count; i++) {
        Position other = products[i].getPosition();
        if (other.row == at.row && other.col == at.col) {
            cout << "Rejected from inventory: that shelf is already used." << endl;
            return false;
        }
    }
    if (count >= MAX_PRODUCTS) {
        cout << "Rejected from inventory: inventory capacity (" << MAX_PRODUCTS << ") reached." << endl;
        return false;
    }
    products[count] = product;
    idIndex.insert(product.getId(), count);
    count++;
    return true;
}

bool Inventory::collectProduct(int id, int qty) {
    int idx = idIndex.findIndex(id);
    if (idx < 0 || idx >= count) {
        cout << "Cannot collect: Product ID " << id << " is not in inventory." << endl;
        return false;
    }
    return products[idx].collectItems(qty);
}

bool Inventory::restockProduct(int id, int qty) {
    int idx = idIndex.findIndex(id);
    if (idx < 0 || idx >= count) {
        cout << "Cannot restock: Product ID " << id << " is not in inventory." << endl;
        return false;
    }
    return products[idx].restockItems(qty);
}

bool Inventory::reserveProduct(int id, int qty) {
    int idx = idIndex.findIndex(id);
    if (idx < 0 || idx >= count) {
        return false;
    }
    return products[idx].reserveStock(qty);
}

bool Inventory::releaseProduct(int id, int qty) {
    int idx = idIndex.findIndex(id);
    if (idx < 0 || idx >= count) {
        return false;
    }
    return products[idx].releaseReservedStock(qty);
}

bool Inventory::pickupReservedProduct(int id, int qty) {
    int idx = idIndex.findIndex(id);
    if (idx < 0 || idx >= count) {
        return false;
    }
    return products[idx].deductReservedAtPickup(qty);
}

bool Inventory::returnPickedProduct(int id, int qty) {
    int idx = idIndex.findIndex(id);
    if (idx < 0 || idx >= count) {
        return false;
    }
    return products[idx].restockItems(qty);
}

int Inventory::getCount() const {
    return count;
}

int Inventory::getMaxCapacity() const {
    return MAX_PRODUCTS;
}

int Inventory::copyProductsToArray(Product outArray[], int maxLen) const {
    int n = (count < maxLen) ? count : maxLen;
    for (int i = 0; i < n; i++) {
        outArray[i] = products[i];
    }
    return n;
}

void Inventory::displayAll() const {
    cout << "Inventory Products (" << count << "/" << MAX_PRODUCTS << "):" << endl;
    for (int i = 0; i < count; i++) {
        products[i].display();
        if (i < count - 1) {
            cout << "------------------------" << endl;
        }
    }
}
