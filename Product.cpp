#include "Product.h"
#include <iostream>
#include <climits>

using namespace std;

Product::Product() {
    id = -1;
    name = "Unknown";
    quantity = 0;
    reservedQuantity = 0;
    price = 0.0;
    position.row = -1;
    position.col = -1;
}

Product::Product(int id, const string& name, int quantity, double price, int r, int c) {
    reservedQuantity = 0;

    if (id > 0) {
        this->id = id;
    } else {
        cout << "Invalid product ID (" << id << ")! Must be positive. Setting ID to -1." << endl;
        this->id = -1;
    }

    if (!name.empty()) {
        this->name = name;
    } else {
        cout << "Invalid product name! Setting name to 'Unknown'." << endl;
        this->name = "Unknown";
    }

    if (quantity >= 0) {
        this->quantity = quantity;
    } else {
        cout << "Invalid quantity (" << quantity << ") for " << this->name << "! Setting quantity to 0." << endl;
        this->quantity = 0;
    }

    if (price >= 0.0) {
        this->price = price;
    } else {
        cout << "Invalid price (" << price << ") for " << this->name << "! Setting price to 0.0." << endl;
        this->price = 0.0;
    }

    // Negative coordinates are rejected here; 6x6 grid bounds are checked by Warehouse
    if (r >= 0 && c >= 0) {
        this->position.row = r;
        this->position.col = c;
    } else {
        cout << "Invalid negative coordinates (" << r << ", " << c << ") for " << this->name
             << "! Setting position to (-1, -1)." << endl;
        this->position.row = -1;
        this->position.col = -1;
    }
}

bool Product::isValid() const {
    return id > 0;
}

int Product::getId() const {
    return id;
}

string Product::getName() const {
    return name;
}

int Product::getQuantity() const {
    return quantity;
}

int Product::getReservedQuantity() const {
    return reservedQuantity;
}

int Product::getAvailableQuantity() const {
    return quantity - reservedQuantity;
}

double Product::getPrice() const {
    return price;
}

Position Product::getPosition() const {
    return position;
}

bool Product::collectItems(int qty) {
    if (!isValid()) {
        cout << "Cannot collect items: product '" << name << "' has an invalid ID." << endl;
        return false;
    }
    if (qty <= 0) {
        cout << "Invalid quantity to collect for " << name << "." << endl;
        return false;
    }
    if (qty > getAvailableQuantity()) {
        cout << "Insufficient stock for " << name << "! Available: " << getAvailableQuantity() << endl;
        return false;
    }
    quantity -= qty;
    cout << "Collected " << qty << " x " << name << ". Remaining: " << quantity << endl;
    return true;
}

bool Product::restockItems(int qty) {
    if (!isValid()) {
        cout << "Cannot restock items: product '" << name << "' has an invalid ID." << endl;
        return false;
    }
    if (qty <= 0) {
        cout << "Invalid quantity to restock for " << name << "." << endl;
        return false;
    }
    if (qty > INT_MAX - quantity) {
        cout << "Restock failed for " << name << ": integer overflow prevented!" << endl;
        return false;
    }
    quantity += qty;
    cout << "Restocked " << qty << " x " << name << ". Total: " << quantity << endl;
    return true;
}

bool Product::reserveStock(int qty) {
    if (!isValid() || qty <= 0 || qty > getAvailableQuantity()) {
        return false;
    }
    reservedQuantity += qty;
    return true;
}

bool Product::releaseReservedStock(int qty) {
    if (!isValid() || qty <= 0 || qty > reservedQuantity) {
        return false;
    }
    reservedQuantity -= qty;
    return true;
}

bool Product::deductReservedAtPickup(int qty) {
    if (!isValid() || qty <= 0 || qty > reservedQuantity || qty > quantity) {
        return false;
    }
    reservedQuantity -= qty;
    quantity -= qty;
    return true;
}

void Product::display() const {
    cout << "Product ID: " << id << endl;
    cout << "Product Name: " << name << endl;
    cout << "Product Quantity: " << quantity
         << " (Reserved: " << reservedQuantity
         << ", Available: " << getAvailableQuantity() << ")" << endl;
    cout << "Product Price: " << price << endl;
    cout << "Product Position: (" << position.row << ", " << position.col << ")" << endl;
}
