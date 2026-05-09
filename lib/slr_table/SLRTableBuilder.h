#pragma once

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

struct Production {
    std::string lhs;
    std::vector<std::string> rhs;
};

struct LR0Item {
    int production_index{};
    int dot_pos{};

    bool operator==(const LR0Item& other) const {
        return production_index == other.production_index && dot_pos == other.dot_pos;
    }

    bool operator<(const LR0Item& other) const {
        if (production_index != other.production_index) {
            return production_index < other.production_index;
        }
        return dot_pos < other.dot_pos;
    }
};

class SLRTableBuilder {
public:
    bool loadGrammar(const std::string& grammar_path);
    void buildAll();

    bool writeFirstFollow(const std::string& output_path) const;
    bool writeLR0Items(const std::string& output_path) const;
    bool writeTableCsv(const std::string& output_path) const;

    const std::vector<std::string>& getConflicts() const { return conflicts_; }

private:
    std::string normalizeSymbol(const std::string& raw) const;
    std::vector<std::string> tokenize(const std::string& text) const;

    void buildSymbolSets();
    void augmentGrammar();
    void computeFirst();
    void computeFollow();

    std::set<LR0Item> closure(const std::set<LR0Item>& items) const;
    std::set<LR0Item> gotoState(const std::set<LR0Item>& items, const std::string& symbol) const;
    void buildCanonicalCollection();
    void buildSLRTable();

    std::set<std::string> firstOfSequence(const std::vector<std::string>& seq, size_t begin) const;
    std::string actionToString(const std::pair<char, int>& action) const;

private:
    static constexpr const char* kEpsilon = "$";
    static constexpr const char* kEndMarker = "EOF";

    std::vector<Production> raw_productions_;
    std::vector<Production> productions_;

    std::string start_symbol_;
    std::string augmented_start_symbol_;

    std::set<std::string> non_terminals_;
    std::set<std::string> terminals_;

    std::map<std::string, std::set<std::string>> first_;
    std::map<std::string, std::set<std::string>> follow_;

    std::vector<std::set<LR0Item>> states_;
    std::map<int, std::map<std::string, int>> transitions_;

    // action[state][terminal] = {'s',next_state} | {'r',production_index} | {'a',0}
    std::map<int, std::map<std::string, std::pair<char, int>>> action_table_;
    std::map<int, std::map<std::string, int>> goto_table_;

    std::map<std::string, std::vector<int>> productions_by_lhs_;
    std::vector<std::string> conflicts_;
};
