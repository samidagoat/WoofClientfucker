#include "star/aho_corasick.hpp"
#include <algorithm>
#include <cctype>
#include <queue>

namespace star {

namespace {
inline uint8_t LowerByte(uint8_t b) {
    return (b >= 'A' && b <= 'Z') ? static_cast<uint8_t>(b + ('a' - 'A')) : b;
}

inline bool IsPrintableAscii(uint8_t b) {
    return b >= 0x20 && b <= 0x7E;
}
} // namespace

void AhoCorasick::AddPattern(const std::string& pattern, uint32_t tag) {
    if (pattern.empty()) return;
    int cur = 0;
    for (unsigned char ch : pattern) {
        uint8_t lb = LowerByte(ch);
        if (nodes_[cur].next[lb] == -1) {
            nodes_[cur].next[lb] = static_cast<int>(nodes_.size());
            nodes_.emplace_back();
        }
        cur = nodes_[cur].next[lb];
    }
    nodes_[cur].outputs.push_back(tag);
    pattern_lengths_.push_back(pattern.size());
    if (min_pattern_len_ == 0 || pattern.size() < min_pattern_len_) {
        min_pattern_len_ = pattern.size();
    }
    built_ = false;
}

void AhoCorasick::Build() {
    std::queue<int> q;
    for (int c = 0; c < 256; ++c) {
        int nxt = nodes_[0].next[c];
        if (nxt != -1) {
            nodes_[nxt].fail = 0;
            q.push(nxt);
        } else {
            nodes_[0].next[c] = 0;
        }
    }

    while (!q.empty()) {
        int u = q.front();
        q.pop();
        for (int c = 0; c < 256; ++c) {
            int v = nodes_[u].next[c];
            if (v != -1) {
                int f = nodes_[u].fail;
                nodes_[v].fail = nodes_[f].next[c];
                const auto& fail_out = nodes_[nodes_[v].fail].outputs;
                if (!fail_out.empty()) {
                    nodes_[v].outputs.insert(nodes_[v].outputs.end(), fail_out.begin(), fail_out.end());
                }
                q.push(v);
            } else {
                nodes_[u].next[c] = nodes_[nodes_[u].fail].next[c];
            }
        }
    }
    built_ = true;
}

template <typename Callback>
void AhoCorasick::ScanAscii(const uint8_t* data, size_t len, Callback&& on_match) const {
    if (!built_ || !data || len == 0) return;
    int state = 0;
    for (size_t i = 0; i < len; ++i) {
        state = nodes_[state].next[LowerByte(data[i])];
        if (!nodes_[state].outputs.empty()) {
            for (uint32_t tag : nodes_[state].outputs) {
                on_match(tag, i);
            }
        }
    }
}

void MatchCollector::SetAndRules(const std::vector<AndRule>& rules) {
    and_rules_ = rules;
}

void MatchCollector::Record(uint32_t tag, const std::string& sample) {
    // try_emplace keeps the first sample per tag with a single hash lookup.
    hits_.try_emplace(tag, sample);
}

void MatchCollector::RecordAndMatch(uint32_t rule_id, const std::string& sample) {
    and_hits_.try_emplace(rule_id, sample);
}

bool MatchCollector::HasTag(uint32_t tag) const {
    return hits_.find(tag) != hits_.end();
}

std::string MatchCollector::GetSample(uint32_t tag) const {
    auto it = hits_.find(tag);
    return (it != hits_.end()) ? it->second : std::string{};
}

bool MatchCollector::HasAndRule(uint32_t rule_id) const {
    return and_hits_.find(rule_id) != and_hits_.end();
}

std::string MatchCollector::GetAndSample(uint32_t rule_id) const {
    auto it = and_hits_.find(rule_id);
    return (it != and_hits_.end()) ? it->second : std::string{};
}

namespace {

// Scans one extracted string and records hits. `local_tags` is reused by the caller
// so a buffer containing thousands of strings allocates at most once.
void ScanStringIntoCollector(const std::string& text, const AhoCorasick& ac, MatchCollector& out_hits,
                             std::vector<uint32_t>& local_tags) {
    local_tags.clear();
    if (text.empty()) return;

    const auto& and_rules = out_hits.GetAndRules();
    // AND rules only apply within a single string of reasonable length (avoids
    // matching unrelated words far apart in a long changelog line).
    const bool track_and = !and_rules.empty() && text.size() <= 256;

    ac.ScanAscii(reinterpret_cast<const uint8_t*>(text.data()), text.size(), [&](uint32_t tag, size_t end_idx) {
        if (!out_hits.HasTag(tag)) {
            size_t start = (end_idx > 48) ? (end_idx - 48) : 0;
            size_t cnt = (std::min)(text.size() - start, size_t{96});
            out_hits.Record(tag, text.substr(start, cnt));
        }
        if (track_and) local_tags.push_back(tag);
    });

    if (!track_and || local_tags.empty()) return;
    for (const auto& rule : and_rules) {
        if (out_hits.HasAndRule(rule.rule_id)) continue;
        bool has_a = std::find(local_tags.begin(), local_tags.end(), rule.tag_a) != local_tags.end();
        bool has_b = std::find(local_tags.begin(), local_tags.end(), rule.tag_b) != local_tags.end();
        if (has_a && has_b) {
            std::string snippet = text.size() > 120 ? text.substr(0, 120) : text;
            out_hits.RecordAndMatch(rule.rule_id, snippet);
        }
    }
}

} // namespace

void ScanStringDirect(const std::string& text, const AhoCorasick& ac, MatchCollector& out_hits) {
    std::vector<uint32_t> local_tags;
    ScanStringIntoCollector(text, ac, out_hits, local_tags);
}

void ExtractStringsAndScan(
    const uint8_t* buf,
    size_t len,
    const AhoCorasick& ac,
    MatchCollector& out_hits,
    size_t min_len) {
    if (!buf || len < min_len) return;

    // Without patterns nothing can match; also skip runs shorter than the shortest
    // pattern, which is very common in binary data and used to cost a full scan.
    const size_t min_pattern = ac.MinPatternLength();
    if (min_pattern == 0) return;
    const size_t effective_min = (std::max)(min_len, min_pattern);

    std::string ascii_run;
    std::string even_run;
    std::string odd_run;
    ascii_run.reserve(256);
    even_run.reserve(128);
    odd_run.reserve(128);
    std::vector<uint32_t> local_tags;

    auto flush = [&](std::string& run) {
        if (run.size() >= effective_min) {
            ScanStringIntoCollector(run, ac, out_hits, local_tags);
        }
        run.clear();
    };

    // One pass over the buffer feeds all three string kinds (printable ASCII plus
    // UTF-16LE on both byte alignments). Previously this walked the buffer three times.
    for (size_t i = 0; i < len; ++i) {
        const uint8_t b = buf[i];
        if (IsPrintableAscii(b)) {
            ascii_run.push_back(static_cast<char>(b));
        } else {
            flush(ascii_run);
        }

        if (i + 1 < len) {
            const bool printable_wide = (buf[i + 1] == 0) && IsPrintableAscii(b);
            std::string& wide_run = ((i & 1) == 0) ? even_run : odd_run;
            if (printable_wide) {
                wide_run.push_back(static_cast<char>(b));
            } else {
                flush(wide_run);
            }
        }
    }
    flush(ascii_run);
    flush(even_run);
    flush(odd_run);
}

} // namespace star
