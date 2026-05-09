#include "SLRTableBuilder.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {

std::string trim(const std::string& s) {
    size_t l = 0;
    while (l < s.size() && std::isspace(static_cast<unsigned char>(s[l]))) {
        ++l;
    }
    size_t r = s.size();
    while (r > l && std::isspace(static_cast<unsigned char>(s[r - 1]))) {
        --r;
    }
    return s.substr(l, r - l);
}

std::string join(const std::vector<std::string>& parts, const std::string& sep) {
    std::ostringstream oss;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) {
            oss << sep;
        }
        oss << parts[i];
    }
    return oss.str();
}

}  // namespace

bool SLRTableBuilder::loadGrammar(const std::string& grammar_path) {
    std::ifstream fin(grammar_path);
    if (!fin.is_open()) {
        std::cerr << "Cannot open grammar file: " << grammar_path << "\n";
        return false;
    }

    raw_productions_.clear();
    std::string line;
    std::string current_lhs;

    while (std::getline(fin, line)) {
        line = trim(line);
        if (line.empty()) continue;
        if (line.rfind("//", 0) == 0 || line.rfind("#", 0) == 0) continue;

        size_t arrow = line.find("->");
        if (arrow != std::string::npos) {
            current_lhs = trim(line.substr(0, arrow));
            std::string rhs_text = trim(line.substr(arrow + 2));
            auto toks = tokenize(rhs_text);
            if (toks.empty()) toks = {kEpsilon};

            // 关键：把 “-> $” 作为 epsilon，内部存成空 RHS
            if (toks.size() == 1 && toks[0] == kEpsilon) {
                toks.clear();
            }

            raw_productions_.push_back({current_lhs, toks});
        } else if (!current_lhs.empty() && line[0] == '|') {
            std::string rhs_text = trim(line.substr(1));
            auto toks = tokenize(rhs_text);
            if (toks.empty()) toks = {kEpsilon};

            // 同样处理 epsilon
            if (toks.size() == 1 && toks[0] == kEpsilon) {
                toks.clear();
            }

            raw_productions_.push_back({current_lhs, toks});
        }
    }

    if (raw_productions_.empty()) {
        std::cerr << "No production loaded from grammar.\n";
        return false;
    }

    start_symbol_ = raw_productions_.front().lhs;
    return true;
}

std::string SLRTableBuilder::normalizeSymbol(const std::string& raw) const {
    std::string s = trim(raw);
    if (s.empty()) {
        return s;
    }
    if (s == ";") {
        return s;
    }
    if (s.front() == '\'' && s.back() == '\'' && s.size() >= 2) {
        s = s.substr(1, s.size() - 2);
    }
    return s;
}

std::vector<std::string> SLRTableBuilder::tokenize(const std::string& text) const {
    std::vector<std::string> out;
    std::string cur;
    bool in_quote = false;

    auto flush = [&]() {
        if (!cur.empty()) {
            std::string t = normalizeSymbol(cur);
            if (!t.empty()) {
                out.push_back(t);
            }
            cur.clear();
        }
    };

    for (char ch : text) {
        if (ch == '\'') {
            cur.push_back(ch);
            in_quote = !in_quote;
        } else if (!in_quote && std::isspace(static_cast<unsigned char>(ch))) {
            flush();
        } else {
            cur.push_back(ch);
        }
    }
    flush();

    return out;
}

void SLRTableBuilder::buildSymbolSets() {
    non_terminals_.clear();
    terminals_.clear();

    for (const auto& p : productions_) {
        non_terminals_.insert(p.lhs);
    }

    for (const auto& p : productions_) {
        for (const auto& sym : p.rhs) {
            if (sym == kEpsilon) {
                continue;
            }
            if (!non_terminals_.count(sym)) {
                terminals_.insert(sym);
            }
        }
    }

    terminals_.erase(kEpsilon);
}

void SLRTableBuilder::augmentGrammar() {
    productions_.clear();
    productions_ = raw_productions_;

    augmented_start_symbol_ = start_symbol_ + "'";
    while (std::any_of(productions_.begin(), productions_.end(), [&](const Production& p) { return p.lhs == augmented_start_symbol_; })) {
        augmented_start_symbol_ += "'";
    }

    productions_.insert(productions_.begin(), {augmented_start_symbol_, {start_symbol_}});

    productions_by_lhs_.clear();
    for (int i = 0; i < static_cast<int>(productions_.size()); ++i) {
        productions_by_lhs_[productions_[i].lhs].push_back(i);
    }
}

std::set<std::string> SLRTableBuilder::firstOfSequence(const std::vector<std::string>& seq, size_t begin) const {
    std::set<std::string> result;
    bool nullable_prefix = true;

    for (size_t i = begin; i < seq.size(); ++i) {
        const std::string& symbol = seq[i];
        nullable_prefix = false;

        auto it = first_.find(symbol);
        if (it == first_.end()) {
            result.insert(symbol);
            return result;
        }

        bool has_eps = false;
        for (const auto& t : it->second) {
            if (t == kEpsilon) {
                has_eps = true;
            } else {
                result.insert(t);
            }
        }

        if (has_eps) {
            nullable_prefix = true;
            continue;
        }
        return result;
    }

    if (nullable_prefix) {
        result.insert(kEpsilon);
    }
    return result;
}

void SLRTableBuilder::computeFirst() {
    first_.clear();

    for (const auto& nt : non_terminals_) {
        first_[nt] = {};
    }
    for (const auto& t : terminals_) {
        first_[t] = {t};
    }
    first_[kEpsilon] = {kEpsilon};

    bool changed = true;
    while (changed) {
        changed = false;
        for (const auto& p : productions_) {
            auto seq_first = firstOfSequence(p.rhs, 0);
            for (const auto& x : seq_first) {
                if (!first_[p.lhs].count(x)) {
                    first_[p.lhs].insert(x);
                    changed = true;
                }
            }
        }
    }
}

void SLRTableBuilder::computeFollow() {
    follow_.clear();
    for (const auto& nt : non_terminals_) {
        follow_[nt] = {};
    }
    follow_[start_symbol_].insert(kEndMarker);

    bool changed = true;
    while (changed) {
        changed = false;
        for (const auto& p : productions_) {
            for (size_t i = 0; i < p.rhs.size(); ++i) {
                const std::string& B = p.rhs[i];
                if (!non_terminals_.count(B)) {
                    continue;
                }

                auto first_beta = firstOfSequence(p.rhs, i + 1);
                bool eps_in_beta = first_beta.count(kEpsilon) > 0;

                for (const auto& x : first_beta) {
                    if (x == kEpsilon) {
                        continue;
                    }
                    if (!follow_[B].count(x)) {
                        follow_[B].insert(x);
                        changed = true;
                    }
                }

                if (eps_in_beta || i + 1 >= p.rhs.size()) {
                    for (const auto& x : follow_[p.lhs]) {
                        if (!follow_[B].count(x)) {
                            follow_[B].insert(x);
                            changed = true;
                        }
                    }
                }
            }
        }
    }
}

std::set<LR0Item> SLRTableBuilder::closure(const std::set<LR0Item>& items) const {
    std::set<LR0Item> result = items;
    bool changed = true;

    while (changed) {
        changed = false;
        std::vector<LR0Item> snapshot(result.begin(), result.end());

        for (const auto& item : snapshot) {
            const auto& prod = productions_[item.production_index];
            if (item.dot_pos >= static_cast<int>(prod.rhs.size())) {
                continue;
            }

            const std::string& B = prod.rhs[item.dot_pos];
            if (!non_terminals_.count(B)) {
                continue;
            }

            auto it = productions_by_lhs_.find(B);
            if (it == productions_by_lhs_.end()) {
                continue;
            }

            for (int idx : it->second) {
                LR0Item new_item{idx, 0};
                if (!result.count(new_item)) {
                    result.insert(new_item);
                    changed = true;
                }
            }
        }
    }

    return result;
}

std::set<LR0Item> SLRTableBuilder::gotoState(const std::set<LR0Item>& items, const std::string& symbol) const {
    std::set<LR0Item> moved;

    for (const auto& item : items) {
        const auto& prod = productions_[item.production_index];
        if (item.dot_pos < static_cast<int>(prod.rhs.size()) && prod.rhs[item.dot_pos] == symbol) {
            moved.insert({item.production_index, item.dot_pos + 1});
        }
    }

    if (moved.empty()) {
        return {};
    }
    return closure(moved);
}

void SLRTableBuilder::buildCanonicalCollection() {
    states_.clear();
    transitions_.clear();

    std::set<LR0Item> start = closure({{0, 0}});
    states_.push_back(start);

    std::vector<std::string> symbols;
    symbols.insert(symbols.end(), terminals_.begin(), terminals_.end());
    symbols.insert(symbols.end(), non_terminals_.begin(), non_terminals_.end());

    for (size_t i = 0; i < states_.size(); ++i) {
        for (const auto& X : symbols) {
            auto next = gotoState(states_[i], X);
            if (next.empty()) {
                continue;
            }

            int target = -1;
            for (int s = 0; s < static_cast<int>(states_.size()); ++s) {
                if (states_[s] == next) {
                    target = s;
                    break;
                }
            }

            if (target == -1) {
                target = static_cast<int>(states_.size());
                states_.push_back(next);
            }

            transitions_[static_cast<int>(i)][X] = target;
        }
    }
}

std::string SLRTableBuilder::actionToString(const std::pair<char, int>& action) const {
    if (action.first == 's') {
        return "s" + std::to_string(action.second);
    }
    if (action.first == 'r') {
        return "r" + std::to_string(action.second);
    }
    if (action.first == 'a') {
        return "acc";
    }
    return "";
}

void SLRTableBuilder::buildSLRTable() {
    action_table_.clear();
    goto_table_.clear();
    conflicts_.clear();

    auto setAction = [&](int state, const std::string& t, std::pair<char, int> v, const std::string& why) {
        auto& slot = action_table_[state][t];

        // 空槽直接填
        if (slot.first == 0) {
            slot = v;
            return;
        }

        // 相同动作重复写，忽略
        if (slot == v) {
            return;
        }

        // 冲突：尝试消解 shift/reduce
        const bool sr_conflict =
            (slot.first == 's' && v.first == 'r') ||
            (slot.first == 'r' && v.first == 's');

        if (sr_conflict) {
            const auto shiftA  = (slot.first == 's') ? slot : v;
            const auto reduceA = (slot.first == 'r') ? slot : v;

            // 用展望符（也就是 t 列）做判定：更接近 LR(1) 的效果
            // 1) '('：更像函数定义/函数调用，优先 shift
            if (t == "(") {
                slot = shiftA;
                conflicts_.push_back(
                    "state " + std::to_string(state) + ", symbol " + t +
                    ": resolved S/R conflict -> " + actionToString(slot) +
                    " (" + why + ", prefer shift on '(')"
                );
                return;
            }

            // 2) '=' ',' ';'：更像变量声明/定义，优先 reduce
            if (t == "=" || t == "," || t == ";") {
                slot = reduceA;
                conflicts_.push_back(
                    "state " + std::to_string(state) + ", symbol " + t +
                    ": resolved S/R conflict -> " + actionToString(slot) +
                    " (" + why + ", prefer reduce on '=',',',';')"
                );
                return;
            }

            // 其它符号：保守策略（保持原 slot，不覆盖）
            conflicts_.push_back(
                "state " + std::to_string(state) + ", symbol " + t + ": " +
                actionToString(slot) + " vs " + actionToString(v) +
                " (" + why + ", unresolved S/R -> keep existing " + actionToString(slot) + ")"
            );
            return;
        }

        // 非 S/R 冲突：记录并保留原 slot（不覆盖）
        conflicts_.push_back(
            "state " + std::to_string(state) + ", symbol " + t + ": " +
            actionToString(slot) + " vs " + actionToString(v) + " (" + why + ")"
        );
    };

    for (int i = 0; i < static_cast<int>(states_.size()); ++i) {
        for (const auto& item : states_[i]) {
            const auto& p = productions_[item.production_index];

            if (item.dot_pos < static_cast<int>(p.rhs.size())) {
                const std::string& a = p.rhs[item.dot_pos];
                auto tr_it = transitions_[i].find(a);
                if (tr_it == transitions_[i].end()) {
                    continue;
                }

                if (terminals_.count(a)) {
                    setAction(i, a, {'s', tr_it->second}, "shift from transition");
                } else if (non_terminals_.count(a)) {
                    goto_table_[i][a] = tr_it->second;
                }
            } else {
                if (item.production_index == 0) {
                    setAction(i, kEndMarker, {'a', 0}, "accept item");
                } else {
                    const auto& A = p.lhs;
                    for (const auto& b : follow_[A]) {
                        setAction(i, b, {'r', item.production_index}, "reduce by follow(" + A + ")");
                    }
                }
            }
        }
    }
}

void SLRTableBuilder::buildAll() {
    augmentGrammar();
    buildSymbolSets();
    computeFirst();
    computeFollow();
    buildCanonicalCollection();
    buildSLRTable();
}

bool SLRTableBuilder::writeFirstFollow(const std::string& output_path) const {
    std::ofstream out(output_path);
    if (!out.is_open()) {
        return false;
    }

    out << "FIRST sets\n";
    for (const auto& nt : non_terminals_) {
        auto it = first_.find(nt);
        if (it == first_.end()) {
            continue;
        }
        std::vector<std::string> elems(it->second.begin(), it->second.end());
        out << "FIRST(" << nt << ") = { " << join(elems, ", ") << " }\n";
    }

    out << "\nFOLLOW sets\n";
    for (const auto& nt : non_terminals_) {
        auto it = follow_.find(nt);
        if (it == follow_.end()) {
            continue;
        }
        std::vector<std::string> elems(it->second.begin(), it->second.end());
        out << "FOLLOW(" << nt << ") = { " << join(elems, ", ") << " }\n";
    }

    return true;
}

bool SLRTableBuilder::writeLR0Items(const std::string& output_path) const {
    std::ofstream out(output_path);
    if (!out.is_open()) {
        return false;
    }

    for (int i = 0; i < static_cast<int>(states_.size()); ++i) {
        out << "I" << i << ":\n";
        for (const auto& item : states_[i]) {
            const auto& p = productions_[item.production_index];
            out << "  [" << p.lhs << " -> ";
            for (int k = 0; k <= static_cast<int>(p.rhs.size()); ++k) {
                if (k == item.dot_pos) {
                    out << ". ";
                }
                if (k < static_cast<int>(p.rhs.size())) {
                    out << p.rhs[k] << " ";
                }
            }
            out << "]\n";
        }
        out << "\n";
    }

    out << "Transitions:\n";
    for (const auto& [s, m] : transitions_) {
        for (const auto& [x, t] : m) {
            out << "I" << s << " --" << x << "--> I" << t << "\n";
        }
    }
    return true;
}

bool SLRTableBuilder::writeTableCsv(const std::string& output_path) const {
    std::ofstream out(output_path);
    if (!out.is_open()) {
        return false;
    }

    auto csvEscape = [](const std::string& s) -> std::string {
        bool need_quote = false;
        for (char c : s) {
            if (c == ',' || c == '"' || c == '\n' || c == '\r') {
                need_quote = true;
                break;
            }
        }
        if (!need_quote) return s;

        std::string t;
        t.reserve(s.size() + 2);
        t.push_back('"');
        for (char c : s) {
            if (c == '"') t += "\"\"";
            else t.push_back(c);
        }
        t.push_back('"');
        return t;
    };

    std::vector<std::string> terminal_cols(terminals_.begin(), terminals_.end());
    if (std::find(terminal_cols.begin(), terminal_cols.end(), kEndMarker) == terminal_cols.end()) {
        terminal_cols.push_back(kEndMarker);
    }

    std::vector<std::string> nonterminal_cols;
    for (const auto& nt : non_terminals_) {
        if (nt != augmented_start_symbol_) {
            nonterminal_cols.push_back(nt);
        }
    }

    out << "state";
    for (const auto& t : terminal_cols) out << "," << csvEscape(t);
    for (const auto& nt : nonterminal_cols) out << "," << csvEscape(nt);
    out << "\n";

    for (int s = 0; s < static_cast<int>(states_.size()); ++s) {
        out << s;
        for (const auto& t : terminal_cols) {
            std::string cell;
            auto a_it = action_table_.find(s);
            if (a_it != action_table_.end()) {
                auto c_it = a_it->second.find(t);
                if (c_it != a_it->second.end()) {
                    cell = actionToString(c_it->second);
                }
            }
            out << "," << csvEscape(cell);
        }

        for (const auto& nt : nonterminal_cols) {
            std::string cell;
            auto g_it = goto_table_.find(s);
            if (g_it != goto_table_.end()) {
                auto c_it = g_it->second.find(nt);
                if (c_it != g_it->second.end()) {
                    cell = std::to_string(c_it->second);
                }
            }
            out << "," << csvEscape(cell);
        }
        out << "\n";
    }

    return true;
}
