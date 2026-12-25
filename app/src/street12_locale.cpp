// street12-nx (2026-12-05, the Switch polish): FIFA Street's text with the Switch's names (the Xbox 360 Controller, Xbox
// LIVE, the Xbox Guide, the Xbox 360 console). The game reads its strings from data/loc/locale.big: a BIG4 archive of
// one t3db database per language (eng_us.db, fre_fr.db, ger_de.db, ita_it.db, spa_es.db). At the first start (and when
// the game's file or the rules change) this makes a copy of the player's own locale.big in the cache folder with the
// rules of street12_locale_rules.txt (beside the NRO) applied to every language's strings, and the VFS serves that copy
// as data/loc/locale.big. The game folder is never written; without the rules file nothing changes.
//
// The database (read on the PC from the game's own files, 2026-12-05): "DB\0\x08", the file size (BE) at 8, its CRC
// at 0x14, one table (its entry's CRC at 0x20); the table's header at 0x24 (the string blob's size at 0x30, the record
// count at 0x34, its CRC at 0x44), three field descriptors from 0x48 (stringid: a 1-byte length, sourcetext: a 2-byte
// length, hashid), 16-byte records (the two strings' offsets in the blob, the hash), then the blob: a Huffman tree
// (4-byte nodes, each child a node index or a character), then each string as its length and its codes (most
// significant bit first). After the blob, zeros to an 8-byte offset and the CRC of everything from 0x48. The CRCs are CRC-32
// (polynomial 04C11DB7, most significant bit first, starting at FFFFFFFF, not inverted). A changed string is encoded
// with the table's own tree and added at the blob's end (the old one stays, unused): every other byte is the game's.

#include "street12_locale.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <system_error>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/string.h>

REXCVAR_DEFINE_BOOL(street12_switch_terms, true, "Street12/UI",
                    "The game's text with the Switch's names (street12_locale_rules.txt beside the NRO), from a "
                    "patched copy of data/loc/locale.big in the cache folder: the game folder is not written")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace rex::filesystem {
void SetHostFileOverride(const std::string& suffix, const std::filesystem::path& replacement);  // host_path_entry.cpp
}

namespace street12 {
namespace {

using Bytes = std::vector<uint8_t>;

uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint16_t Be16(const uint8_t* p) { return uint16_t(p[0] << 8 | p[1]); }
void PutBe32(uint8_t* p, uint32_t v) {
  p[0] = uint8_t(v >> 24);
  p[1] = uint8_t(v >> 16);
  p[2] = uint8_t(v >> 8);
  p[3] = uint8_t(v);
}

uint32_t Crc(const uint8_t* data, size_t size) {
  static uint32_t table[256];
  static bool made = false;
  if (!made) {
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t c = i << 24;
      for (int k = 0; k < 8; ++k) c = (c & 0x80000000u) ? (c << 1) ^ 0x04C11DB7u : c << 1;
      table[i] = c;
    }
    made = true;
  }
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < size; ++i) c = (c << 8) ^ table[(c >> 24) ^ data[i]];
  return c;
}

bool ReadFile(const std::filesystem::path& path, Bytes& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  f.seekg(0, std::ios::end);
  out.resize(size_t(f.tellg()));
  f.seekg(0);
  f.read(reinterpret_cast<char*>(out.data()), std::streamsize(out.size()));
  return bool(f);
}

// ---- the rules -------------------------------------------------------------------------------------------------------

struct Rule {
  std::string lang;    // "*": every language
  char mode = 0;       // '=': the whole string only, '<': in a string of 40 bytes or less
  std::string from;    // \x01 stands for "a space or a no-break space"
  std::string to;
};

std::vector<Rule> LoadRules(const std::filesystem::path& path, std::string& text) {
  std::vector<Rule> rules;
  Bytes bytes;
  if (!ReadFile(path, bytes)) return rules;
  text.assign(bytes.begin(), bytes.end());
  size_t at = 0;
  while (at < text.size()) {
    size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    std::string line = text.substr(at, end - at);
    at = end + 1;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    const size_t t1 = line.find('\t'), t2 = t1 == std::string::npos ? t1 : line.find('\t', t1 + 1);
    if (t2 == std::string::npos) continue;
    Rule r;
    r.lang = line.substr(0, t1);
    r.from = line.substr(t1 + 1, t2 - t1 - 1);
    r.to = line.substr(t2 + 1);
    if (!r.from.empty() && (r.from[0] == '=' || r.from[0] == '<')) {
      r.mode = r.from[0];
      r.from.erase(0, 1);
    }
    auto unescape = [](std::string s, bool pattern) {
      std::string out;
      for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size() && (s[i + 1] == 's' || s[i + 1] == '_')) {
          if (s[i + 1] == 's' && pattern) out += '\x01';
          else out += "\xC2\xA0";
          ++i;
        } else {
          out += s[i];
        }
      }
      return out;
    };
    r.from = unescape(r.from, true);
    r.to = unescape(r.to, false);
    if (!r.from.empty()) rules.push_back(std::move(r));
  }
  return rules;
}

// The length of the pattern's match at s[at], or -1.
int MatchAt(const std::string& s, size_t at, const std::string& pattern) {
  size_t i = at;
  for (char p : pattern) {
    if (p == '\x01') {
      if (i < s.size() && s[i] == ' ') {
        i += 1;
      } else if (i + 1 < s.size() && uint8_t(s[i]) == 0xC2 && uint8_t(s[i + 1]) == 0xA0) {
        i += 2;
      } else {
        return -1;
      }
    } else {
      if (i >= s.size() || s[i] != p) return -1;
      ++i;
    }
  }
  return int(i - at);
}

std::string Apply(const std::vector<Rule>& rules, const std::string& lang, const std::string& original) {
  std::string s = original;
  for (const Rule& r : rules) {
    if (r.lang != "*" && r.lang != lang) continue;
    if (r.mode == '=') {
      if (MatchAt(s, 0, r.from) == int(s.size())) s = r.to;
      continue;
    }
    if (r.mode == '<' && original.size() > 40) continue;
    std::string out;
    size_t i = 0;
    bool changed = false;
    while (i < s.size()) {
      const int n = MatchAt(s, i, r.from);
      if (n > 0) {
        out += r.to;
        i += size_t(n);
        changed = true;
      } else {
        out += s[i++];
      }
    }
    if (changed) s = std::move(out);
  }
  return s;
}

// ---- one database ----------------------------------------------------------------------------------------------------

struct Database {
  const Bytes& d;
  uint32_t records = 0, blob_size = 0, base = 0, tree_size = 0;
  std::vector<std::vector<uint8_t>> codes = std::vector<std::vector<uint8_t>>(256);  // a character's bits
  std::vector<bool> coded = std::vector<bool>(256, false);

  explicit Database(const Bytes& bytes) : d(bytes) {}

  bool Parse() {
    if (d.size() < 0x80 || std::memcmp(d.data(), "DB\0\x08", 4) != 0 || Be32(&d[0x10]) != 1) return false;
    // The fields: stringid (a 1-byte length) at bit 0, sourcetext (a 2-byte length) at bit 32, hashid at bit 64.
    if (d[0x3C] != 3 || Be32(&d[0x28]) != 16 || std::memcmp(&d[0x50], "VhAs", 4) != 0 ||
        std::memcmp(&d[0x60], "bYbZ", 4) != 0 || Be32(&d[0x5C]) != 0x20)
      return false;
    blob_size = Be32(&d[0x30]);
    records = Be16(&d[0x34]);
    base = 0x78 + 16 * records;
    if (size_t(base) + blob_size + 4 > d.size()) return false;
    uint32_t first = UINT32_MAX;
    for (uint32_t i = 0; i < records; ++i)
      for (int f = 0; f < 2; ++f) {
        const uint32_t off = Be32(&d[0x78 + 16 * i + 4 * f]);
        if (off != UINT32_MAX && off < first) first = off;
      }
    tree_size = first;
    if (tree_size == UINT32_MAX || tree_size % 4 || tree_size > blob_size) return false;
    std::vector<uint8_t> path;
    return Walk(0, path, 0);
  }

  bool Walk(uint32_t node, std::vector<uint8_t>& path, int depth) {
    if (depth > 64 || (node + 1) * 4 > tree_size) return false;
    for (int bit = 0; bit < 2; ++bit) {
      const uint8_t idx = d[base + node * 4 + bit * 2], ch = d[base + node * 4 + bit * 2 + 1];
      path.push_back(uint8_t(bit));
      if (idx == 0) {
        codes[ch] = path;
        coded[ch] = true;
      } else if (!Walk(idx, path, depth + 1)) {
        return false;
      }
      path.pop_back();
    }
    return true;
  }

  bool Decode(uint32_t off, bool wide, std::string& out) const {
    size_t p = size_t(base) + off;
    if (p + 2 > d.size()) return false;
    const uint32_t n = wide ? Be16(&d[p]) : d[p];
    size_t bit = wide ? 16 : 8;
    uint32_t node = 0;
    out.clear();
    while (out.size() < n) {
      const size_t byte = p + bit / 8;
      if (byte >= d.size()) return false;
      const int b = (d[byte] >> (7 - bit % 8)) & 1;
      ++bit;
      const uint8_t idx = d[base + node * 4 + b * 2], ch = d[base + node * 4 + b * 2 + 1];
      if (idx == 0) {
        out += char(ch);
        node = 0;
      } else {
        node = idx;
        if ((node + 1) * 4 > tree_size) return false;
      }
    }
    return true;
  }

  bool Encode(const std::string& s, Bytes& out) const {
    if (s.size() > 0xFFFF) return false;
    out = {uint8_t(s.size() >> 8), uint8_t(s.size())};
    uint8_t acc = 0;
    int used = 0;
    for (char c : s) {
      const uint8_t ch = uint8_t(c);
      if (!coded[ch]) return false;
      for (uint8_t b : codes[ch]) {
        acc = uint8_t(acc << 1 | b);
        if (++used == 8) {
          out.push_back(acc);
          acc = 0;
          used = 0;
        }
      }
    }
    if (used) out.push_back(uint8_t(acc << (8 - used)));
    return true;
  }
};

// The database with the rules applied to its sourcetext strings; false when it is not one this knows (left as it is).
bool PatchDatabase(const Bytes& in, const std::string& lang, const std::vector<Rule>& rules, Bytes& out, int& changed) {
  Database db(in);
  if (!db.Parse()) return false;
  out.assign(in.begin(), in.begin() + db.base + db.blob_size);
  std::string text;
  changed = 0;
  for (uint32_t i = 0; i < db.records; ++i) {
    const uint32_t off = Be32(&in[0x78 + 16 * i + 4]);
    if (off == UINT32_MAX || !db.Decode(off, true, text)) continue;
    const std::string patched = Apply(rules, lang, text);
    Bytes code;
    if (patched == text || !db.Encode(patched, code)) continue;
    PutBe32(&out[0x78 + 16 * i + 4], uint32_t(out.size() - db.base));
    out.insert(out.end(), code.begin(), code.end());
    ++changed;
  }
  PutBe32(&out[0x30], uint32_t(out.size() - db.base));
  while (out.size() % 8) out.push_back(0);  // as the game's files: zeros to an 8-byte offset, then the CRC
  PutBe32(&out[0x08], uint32_t(out.size() + 4));
  PutBe32(&out[0x14], Crc(&out[0], 0x14));
  PutBe32(&out[0x20], Crc(&out[0x18], 8));
  PutBe32(&out[0x44], Crc(&out[0x24], 0x20));
  const uint32_t crc = Crc(&out[0x48], out.size() - 0x48);
  out.resize(out.size() + 4);
  PutBe32(&out[out.size() - 4], crc);
  return true;
}

// ---- the archive -----------------------------------------------------------------------------------------------------

bool PatchArchive(const Bytes& in, const std::vector<Rule>& rules, Bytes& out) {
  if (in.size() < 16 || std::memcmp(in.data(), "BIG4", 4) != 0) return false;
  const uint32_t count = Be32(&in[8]), header = Be32(&in[12]);
  if (header > in.size()) return false;
  struct File {
    uint32_t name_at, offset, size;
    std::string name;
  };
  std::vector<File> files;
  size_t p = 16;
  for (uint32_t i = 0; i < count; ++i) {
    if (p + 9 > header) return false;
    File f{uint32_t(p), Be32(&in[p]), Be32(&in[p + 4]), {}};
    size_t e = p + 8;
    while (e < header && in[e]) ++e;
    f.name.assign(reinterpret_cast<const char*>(&in[p + 8]), e - p - 8);
    if (size_t(f.offset) + f.size > in.size()) return false;
    files.push_back(std::move(f));
    p = e + 1;
  }
  out.assign(in.begin(), in.begin() + files.front().offset);  // the header as it is (offsets and sizes set below)
  int total = 0;
  for (File& f : files) {
    while (out.size() % 64) out.push_back(0);
    const uint32_t offset = uint32_t(out.size());
    Bytes data(in.begin() + f.offset, in.begin() + f.offset + f.size);
    const size_t slash = f.name.find_last_of('/');
    const std::string base = f.name.substr(slash == std::string::npos ? 0 : slash + 1);
    if (base.size() > 3 && base.compare(base.size() - 3, 3, ".db") == 0) {
      Bytes patched;
      int changed = 0;
      if (PatchDatabase(data, base.substr(0, base.size() - 3), rules, patched, changed)) {
        data.swap(patched);
        total += changed;
        REXLOG_INFO("[street12] text: {}: {} strings with the Switch's names", f.name, changed);
      } else {
        REXLOG_WARN("[street12] text: {} is not a database this knows: left as it is", f.name);
      }
    }
    PutBe32(&out[f.name_at], offset);
    PutBe32(&out[f.name_at + 4], uint32_t(data.size()));
    out.insert(out.end(), data.begin(), data.end());
  }
  while (out.size() % 16) out.push_back(0);
  const uint32_t size = uint32_t(out.size());
  out[4] = uint8_t(size), out[5] = uint8_t(size >> 8), out[6] = uint8_t(size >> 16), out[7] = uint8_t(size >> 24);
  return total > 0;
}

}  // namespace

void PrepareLocale(const std::filesystem::path& game_root, const std::filesystem::path& cache_root) {
  if (!REXCVAR_GET(street12_switch_terms) || game_root.empty() || cache_root.empty()) return;
  const std::filesystem::path source = game_root / "data" / "loc" / "locale.big";
  const std::filesystem::path rules_path = rex::filesystem::GetExecutableFolder() / "street12_locale_rules.txt";
  std::error_code ec;
  if (!std::filesystem::is_regular_file(source, ec)) return;
  std::string rules_text;
  const std::vector<Rule> rules = LoadRules(rules_path, rules_text);
  if (rules.empty()) {
    REXLOG_INFO("[street12] text: no {} : the game's own names", rex::path_to_utf8(rules_path));
    return;
  }
  const std::filesystem::path target = cache_root / "street12_locale.big";
  const std::filesystem::path stamp_path = cache_root / "street12_locale.stamp";
  // What the copy was made from: the game file's size and time and the rules (a change in either makes it again).
  const auto time = std::filesystem::last_write_time(source, ec).time_since_epoch().count();
  const std::string stamp = std::to_string(std::filesystem::file_size(source, ec)) + " " + std::to_string(time) + " " +
                            std::to_string(Crc(reinterpret_cast<const uint8_t*>(rules_text.data()), rules_text.size())) +
                            " 2\n";  // 2: the patcher's version (a new one makes the copy again)
  Bytes old_stamp;
  if (!(ReadFile(stamp_path, old_stamp) && std::string(old_stamp.begin(), old_stamp.end()) == stamp &&
        std::filesystem::is_regular_file(target, ec))) {
    Bytes in, out;
    if (!ReadFile(source, in) || !PatchArchive(in, rules, out)) {
      REXLOG_WARN("[street12] text: {} not patched: the game's own names", rex::path_to_utf8(source));
      return;
    }
    std::filesystem::create_directories(cache_root, ec);
    const std::filesystem::path temp = cache_root / "street12_locale.big.new";
    {
      std::ofstream f(temp, std::ios::binary | std::ios::trunc);
      f.write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
      if (!f) {
        REXLOG_WARN("[street12] text: could not write {}", rex::path_to_utf8(temp));
        return;
      }
    }
    std::filesystem::remove(target, ec);
    std::filesystem::rename(temp, target, ec);
    if (ec) {
      REXLOG_WARN("[street12] text: could not write {} ({})", rex::path_to_utf8(target), ec.message());
      return;
    }
    std::ofstream(stamp_path, std::ios::binary | std::ios::trunc) << stamp;
    REXLOG_INFO("[street12] text: {} made ({} bytes)", rex::path_to_utf8(target), out.size());
  }
  rex::filesystem::SetHostFileOverride("/data/loc/locale.big", target);
}

}  // namespace street12
