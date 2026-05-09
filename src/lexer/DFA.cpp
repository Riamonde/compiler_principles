#include "Lexer.hpp"
#include <algorithm>
#include <cctype>
#include <map>
#include <queue>
#include <stack>

// 构造 C-- 词法规则对应 NFA
std::vector<NFAState> Lexer::build_cminus_nfa() const {
  std::vector<NFAState> nfa(10);
  for (int i = 0; i < 10; ++i) {
    nfa[i].id = i;
    nfa[i].is_end = false;
  }

  nfa[0].edges.push_back({'L', 1});
  nfa[1].edges.push_back({'L', 1});
  nfa[1].edges.push_back({'D', 1});
  nfa[1].is_end = true;
  nfa[1].token_type = "IDN";

  nfa[0].edges.push_back({'D', 2});
  nfa[2].edges.push_back({'D', 2});
  nfa[2].is_end = true;
  nfa[2].token_type = "INT";

  nfa[2].edges.push_back({'.', 3});
  nfa[3].edges.push_back({'D', 4});
  nfa[4].edges.push_back({'D', 4});
  nfa[4].is_end = true;
  nfa[4].token_type = "FLOAT";

  nfa[0].edges.push_back({'S', 5});
  nfa[5].is_end = true;
  nfa[5].token_type = "SYMBOL";
  nfa[5].edges.push_back({'S', 6});
  nfa[6].is_end = true;
  nfa[6].token_type = "SYMBOL";

  return nfa;
}

// 计算 epsilon 闭包
std::set<int> Lexer::epsilon_closure(const std::set<int> &states,
                                     const std::vector<NFAState> &nfa) const {
  std::set<int> closure = states;
  std::stack<int> st;
  for (int s : states) {
    st.push(s);
  }

  while (!st.empty()) {
    int u = st.top();
    st.pop();
    for (const auto &e : nfa[u].edges) {
      if (e.label == EPSILON && !closure.count(e.to)) {
        closure.insert(e.to);
        st.push(e.to);
      }
    }
  }

  return closure;
}

// 计算 move(T, a)
std::set<int> Lexer::move(const std::set<int> &states, char a,
                          const std::vector<NFAState> &nfa) const {
  std::set<int> out;
  for (int s : states) {
    for (const auto &e : nfa[s].edges) {
      if (e.label == a) {
        out.insert(e.to);
      }
    }
  }
  return out;
}

// 子集构造：NFA -> DFA
std::vector<DFAState> Lexer::nfa_to_dfa(const std::vector<NFAState> &nfa) const {
  std::vector<DFAState> dfa;
  std::map<std::set<int>, int> subset_id;
  std::queue<std::set<int>> q;
  const std::vector<char> alphabet = {'L', 'D', '.', 'S'};

  std::set<int> start = epsilon_closure({0}, nfa);
  subset_id[start] = 0;
  q.push(start);

  DFAState s0;
  s0.id = 0;
  s0.nfa_indices = start;
  for (int n : start) {
    if (nfa[n].is_end) {
      s0.is_end = true;
      s0.token_type = nfa[n].token_type;
      break;
    }
  }
  dfa.push_back(s0);

  while (!q.empty()) {
    std::set<int> cur_set = q.front();
    q.pop();
    int cur_id = subset_id[cur_set];

    for (char a : alphabet) {
      std::set<int> mv = move(cur_set, a, nfa);
      if (mv.empty()) {
        continue;
      }
      std::set<int> nxt = epsilon_closure(mv, nfa);

      if (!subset_id.count(nxt)) {
        int nid = static_cast<int>(dfa.size());
        subset_id[nxt] = nid;
        q.push(nxt);

        DFAState ns;
        ns.id = nid;
        ns.nfa_indices = nxt;
        for (int n : nxt) {
          if (nfa[n].is_end) {
            ns.is_end = true;
            ns.token_type = nfa[n].token_type;
            break;
          }
        }
        dfa.push_back(ns);
      }

      dfa[cur_id].next[a] = subset_id[nxt];
    }
  }

  return dfa;
}

// DFA 最小化
std::vector<DFAState> Lexer::minimize_dfa(const std::vector<DFAState> &dfa) const {
  if (dfa.empty()) {
    return dfa;
  }

  std::vector<std::set<int>> partitions;
  std::map<std::string, std::set<int>> final_groups;
  std::set<int> non_final;
  const std::vector<char> alphabet = {'L', 'D', '.', 'S'};

  for (const auto &st : dfa) {
    if (st.is_end) {
      final_groups[st.token_type].insert(st.id);
    } else {
      non_final.insert(st.id);
    }
  }
  if (!non_final.empty()) {
    partitions.push_back(non_final);
  }
  for (const auto &kv : final_groups) {
    partitions.push_back(kv.second);
  }

  bool changed = true;
  while (changed) {
    changed = false;
    std::vector<std::set<int>> new_partitions;

    for (const auto &group : partitions) {
      if (group.size() <= 1) {
        new_partitions.push_back(group);
        continue;
      }

      std::map<std::vector<int>, std::set<int>> split_map;
      for (int sid : group) {
        std::vector<int> signature;
        for (char a : alphabet) {
          int pid = -1;
          auto itn = dfa[sid].next.find(a);
          if (itn != dfa[sid].next.end()) {
            int to = itn->second;
            for (int i = 0; i < static_cast<int>(partitions.size()); ++i) {
              if (partitions[i].count(to)) {
                pid = i;
                break;
              }
            }
          }
          signature.push_back(pid);
        }
        split_map[signature].insert(sid);
      }

      if (split_map.size() > 1) {
        changed = true;
      }
      for (const auto &kv : split_map) {
        new_partitions.push_back(kv.second);
      }
    }

    partitions.swap(new_partitions);
  }

  // 保证含初态(0)的分组排第一个
  int start_idx = 0;
  for (int i = 0; i < static_cast<int>(partitions.size()); ++i) {
    if (partitions[i].count(0)) {
      start_idx = i;
      break;
    }
  }
  if (start_idx != 0) {
    std::swap(partitions[0], partitions[start_idx]);
  }

  std::vector<int> state_map(dfa.size(), -1);
  for (int i = 0; i < static_cast<int>(partitions.size()); ++i) {
    for (int old_id : partitions[i]) {
      state_map[old_id] = i;
    }
  }

  std::vector<DFAState> min_dfa(partitions.size());
  for (int i = 0; i < static_cast<int>(partitions.size()); ++i) {
    int rep = *partitions[i].begin();
    min_dfa[i] = dfa[rep];
    min_dfa[i].id = i;
    min_dfa[i].next.clear();

    for (const auto &tr : dfa[rep].next) {
      min_dfa[i].next[tr.first] = state_map[tr.second];
    }
  }

  return min_dfa;
}

// 字符分类到 DFA 输入类
Lexer::CharClass Lexer::get_char_class(char c) const {
  unsigned char uc = static_cast<unsigned char>(c);
  if (std::isalpha(uc) || c == '_')
    return CharClass::LETTER;
  if (std::isdigit(uc))
    return CharClass::DIGIT;
  if (c == '.')
    return CharClass::DOT;
  if (std::ispunct(uc))
    return CharClass::SYMBOL;
  return CharClass::OTHER;
}
