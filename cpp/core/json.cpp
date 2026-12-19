#include "core/json.hpp"

#include "core/utf8.hpp"

#include <charconv>

namespace oa::json {
namespace {

constexpr std::size_t kMaxDepth = 10000;

bool is_digit(char c) { return c >= '0' && c <= '9'; }

int hex_digit(char c) {
    if (is_digit(c)) return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// The caller guarantees four hexadecimal digits.
char32_t hex4(std::string_view text) {
    char32_t code = 0;
    for (const char c : text.substr(0, 4)) code = code * 16 + hex_digit(c);
    return code;
}

// Moves over the text checking its syntax. Every function returns false, or an
// empty view, on an error.
class Scanner {
public:
    explicit Scanner(std::string_view text) : text_(text) {}

    void spaces() {
        while (at(' ') || at('\t') || at('\n') || at('\r')) ++pos_;
    }

    bool at(char c) const { return pos_ < text_.size() && text_[pos_] == c; }

    bool take(char c) {
        if (!at(c)) return false;
        ++pos_;
        return true;
    }

    bool at_end() const { return pos_ == text_.size(); }

    std::string_view string() {
        const std::size_t start = pos_;
        if (!take('"')) return {};
        while (!at_end()) {
            const char c = text_[pos_++];
            if (c == '"') return text_.substr(start, pos_ - start);
            if (static_cast<unsigned char>(c) < 0x20) return {};
            if (c == '\\' && !escape()) return {};
        }
        return {};
    }

    // Key and colon.
    std::string_view key() {
        spaces();
        const std::string_view raw = string();
        spaces();
        return take(':') ? raw : std::string_view{};
    }

    // A whole value. It does not recurse, so deep nesting cannot use up the stack.
    std::string_view value() {
        spaces();
        const std::size_t start = pos_;
        std::vector<char> open;
        for (;;) {
            spaces();
            if (at('{') || at('[')) {
                open.push_back(text_[pos_++]);
                if (open.size() > kMaxDepth) return {};
                spaces();
                if (!at(closer(open.back()))) {
                    if (open.back() == '{' && key().empty()) return {};
                    continue;
                }
            } else if (!scalar()) {
                return {};
            }
            for (;;) {
                if (open.empty()) return text_.substr(start, pos_ - start);
                spaces();
                if (take(',')) {
                    if (open.back() == '{' && key().empty()) return {};
                    break;
                }
                if (!take(closer(open.back()))) return {};
                open.pop_back();
            }
        }
    }

private:
    static char closer(char opener) { return opener == '{' ? '}' : ']'; }

    bool escape() {
        if (at_end()) return false;
        const char c = text_[pos_++];
        if (c != 'u') return std::string_view{"\"\\/bfnrt"}.contains(c);
        for (int i = 0; i < 4; ++i, ++pos_) {
            if (at_end() || hex_digit(text_[pos_]) < 0) return false;
        }
        return true;
    }

    bool digits() {
        const std::size_t start = pos_;
        while (!at_end() && is_digit(text_[pos_])) ++pos_;
        return pos_ > start;
    }

    bool number() {
        take('-');
        if (!take('0') && !digits()) return false;
        if (take('.') && !digits()) return false;
        if (take('e') || take('E')) {
            if (!take('+')) take('-');
            return digits();
        }
        return true;
    }

    bool scalar() {
        if (at('"')) return !string().empty();
        for (const std::string_view word : {"null", "true", "false"}) {
            if (text_.substr(pos_).starts_with(word)) {
                pos_ += word.size();
                return true;
            }
        }
        return number();
    }

    std::string_view text_;
    std::size_t pos_ = 0;
};

}  // namespace

std::optional<bool> Value::as_bool() const {
    if (raw == "true") return true;
    if (raw == "false") return false;
    return {};
}

std::optional<std::int64_t> Value::as_integer() const {
    std::int64_t number = 0;
    const char* end = raw.data() + raw.size();
    const auto [stop, error] = std::from_chars(raw.data(), end, number);
    if (error != std::errc{} || stop != end) return {};
    return number;
}

std::optional<std::string> Value::as_string() const {
    if (!raw.starts_with('"')) return {};
    std::string out;
    std::string_view rest = raw.substr(1, raw.size() - 2);
    while (!rest.empty()) {
        if (rest[0] != '\\') {
            const Decoded next = decode_utf8(rest);
            append_utf8(out, next.code);
            rest.remove_prefix(next.size);
            continue;
        }
        const char kind = rest[1];
        rest.remove_prefix(2);
        if (kind != 'u') {
            constexpr std::string_view names = "\"\\/bfnrt";
            out += "\"\\/\b\f\n\r\t"[names.find(kind)];
            continue;
        }
        char32_t code = hex4(rest);
        rest.remove_prefix(4);
        if (is_surrogate(code)) {
            const char32_t low = code < 0xDC00 && rest.starts_with("\\u") ? hex4(rest.substr(2)) : 0;
            if (low >= 0xDC00 && low < 0xE000) {
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                rest.remove_prefix(6);
            } else {
                code = kReplacement;
            }
        }
        append_utf8(out, code);
    }
    return out;
}

std::optional<std::vector<Member>> parse_object(std::string_view text) {
    Scanner whole(text);
    const std::string_view root = whole.value();
    whole.spaces();
    if (!root.starts_with('{') || !whole.at_end()) return {};

    std::vector<Member> members;
    Scanner in(root);
    in.take('{');
    in.spaces();
    if (in.take('}')) return members;
    do {
        const Value key{in.key()};
        members.push_back({*key.as_string(), Value{in.value()}});
        in.spaces();
    } while (in.take(','));
    return members;
}

void append_string(std::string& out, std::string_view text) {
    const auto append_code = [&out](char32_t code) {
        out += "\\u";
        for (int shift = 12; shift >= 0; shift -= 4) out += "0123456789abcdef"[code >> shift & 0xF];
    };
    out += '"';
    while (!text.empty()) {
        const Decoded next = decode_utf8(text);
        const std::size_t short_form = next.code < 0x80
            ? std::string_view{"\"\\\b\f\n\r\t"}.find(static_cast<char>(next.code))
            : std::string_view::npos;
        if (short_form != std::string_view::npos) {
            out += '\\';
            out += "\"\\bfnrt"[short_form];
        } else if (!next.valid || next.code < 0x20 || next.code == '<' || next.code == '>' ||
                   next.code == '&' || next.code == 0x2028 || next.code == 0x2029) {
            append_code(next.code);
        } else {
            out += text.substr(0, next.size);
        }
        text.remove_prefix(next.size);
    }
    out += '"';
}

}  // namespace oa::json
