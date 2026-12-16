#ifndef ACTIVITY_LOG_H
#define ACTIVITY_LOG_H

#include <iostream>
#include <string>

// Hand-built linked list of simulation events (new entries go to the tail)
class ActivityLog {
    struct Node {
        int step;
        std::string message;
        Node* next;
    };
    Node* head;
    Node* tail;
    int count;

public:
    ActivityLog() : head(nullptr), tail(nullptr), count(0) {}
    ActivityLog(const ActivityLog&) = delete;
    ActivityLog& operator=(const ActivityLog&) = delete;
    ~ActivityLog() {
        while (head != nullptr) {
            Node* old = head;
            head = head->next;
            delete old;
        }
    }

    void addEntry(int step, const std::string& message) {
        Node* node = new Node{step, message, nullptr};
        if (tail == nullptr) {
            head = node;
        } else {
            tail->next = node;
        }
        tail = node;
        count++;
    }

    int getCount() const { return count; }

    void display() const {
        if (head == nullptr) {
            std::cout << "Activity log is empty." << std::endl;
        }
        for (Node* n = head; n != nullptr; n = n->next) {
            std::cout << "[step " << n->step << "] " << n->message << std::endl;
        }
    }
};

#endif
