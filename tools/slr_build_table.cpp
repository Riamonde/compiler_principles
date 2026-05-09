#include "../lib/slr_table/SLRTableBuilder.h"

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    // 默认使用项目的 data/grammar.txt
    std::string grammarPath = "data/grammar.txt";
    if (argc > 1) {
        grammarPath = argv[1];
    }

    SLRTableBuilder builder;
    if (!builder.loadGrammar(grammarPath)) {
        std::cerr << "Failed to load grammar file: " << grammarPath << "\n";
        return 1;
    }

    builder.buildAll();

    if (!builder.writeFirstFollow("data/first_follow.txt")) {
        std::cerr << "Failed to write data/first_follow.txt\n";
        return 1;
    }
    if (!builder.writeLR0Items("data/lr0_items.txt")) {
        std::cerr << "Failed to write data/lr0_items.txt\n";
        return 1;
    }
    if (!builder.writeTableCsv("data/table.csv")) {
        std::cerr << "Failed to write data/table.csv\n";
        return 1;
    }

    const auto& conflicts = builder.getConflicts();
    if (!conflicts.empty()) {
        std::cout << "SLR table generated with conflicts:\n";
        for (const auto& c : conflicts) {
            std::cout << "  - " << c << "\n";
        }
    } else {
        std::cout << "SLR table generated successfully.\n";
    }

    std::cout << "Outputs written to: data/first_follow.txt, data/lr0_items.txt, data/table.csv\n";
    return 0;
}