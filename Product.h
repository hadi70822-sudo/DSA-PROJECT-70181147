#ifndef PRODUCT_H
#define PRODUCT_H

#include <string>
#include "Position.h"

// Manages product details, physical stock, and order reservations
class Product {
private:
    int id;
    std::string name;
    int quantity;
    int reservedQuantity;
    double price;
    Position position;

public:
    Product();
    Product(int id, const std::string& name, int quantity, double price, int r, int c);

    bool isValid() const;

    int getId() const;
    std::string getName() const;
    int getQuantity() const;
    int getReservedQuantity() const;
    int getAvailableQuantity() const;
    double getPrice() const;
    Position getPosition() const;

    bool collectItems(int qty);
    bool restockItems(int qty);

    bool reserveStock(int qty);
    bool releaseReservedStock(int qty);
    bool deductReservedAtPickup(int qty);

    void display() const;
};

#endif
