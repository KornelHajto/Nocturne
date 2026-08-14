/// @file rcu_swap_example.cpp
/// @brief Example: Lock-free database hot-swap with RcuSwap
///
/// Compile: g++ -std=c++20 -pthread -I include rcu_swap_example.cpp -o rcu_swap_example

#include "nocturne/rcu_swap.h"
#include <iostream>
#include <thread>
#include <vector>

// Simulated signature database
struct SignatureDB {
    std::vector<std::string> signatures;
};

int main() {
    nocturne::RcuSwap<SignatureDB> db;

    // Load initial database
    auto* initial = new SignatureDB{{"sig1", "sig2", "sig3"}};
    db.store(initial);

    // Reader thread: safely read the database
    std::thread reader([&]() {
        for (int i = 0; i < 5; ++i) {
            nocturne::EpochGuard guard(db.epoch_manager());
            auto* snap = db.load();
            if (snap) {
                std::cout << "Reader sees " << snap->signatures.size()
                          << " signatures" << std::endl;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    });

    // Writer thread: hot-swap the database
    std::thread writer([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
        auto* updated = new SignatureDB{{"sig1", "sig2", "sig3", "sig4", "sig5"}};
        db.store(updated);
        std::cout << "Writer: database updated (5 signatures)" << std::endl;
    });

    reader.join();
    writer.join();

    // Final state
    nocturne::EpochGuard guard(db.epoch_manager());
    std::cout << "Final: " << db.load()->signatures.size() << " signatures" << std::endl;

    return 0;
}
