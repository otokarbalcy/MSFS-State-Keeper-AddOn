#include "ProfileCodec.h"

#include <cctype>
#include <cstdlib>
#include <iomanip>
#include <sstream>

namespace statekeeper {
namespace {

class JsonCursor {
public:
    explicit JsonCursor(const std::string& text) : text_(text) {}

    bool consume(char expected) {
        whitespace();
        if (position_ >= text_.size() || text_[position_] != expected) {
            return false;
        }
        ++position_;
        return true;
    }

    bool string(std::string& value) {
        whitespace();
        if (position_ >= text_.size() || text_[position_] != '"') {
            return false;
        }
        ++position_;
        value.clear();
        while (position_ < text_.size()) {
            const char ch = text_[position_++];
            if (ch == '"') {
                return true;
            }
            if (ch != '\\') {
                value.push_back(ch);
                continue;
            }
            if (position_ >= text_.size()) {
                return false;
            }
            const char escaped = text_[position_++];
            switch (escaped) {
            case '"': value.push_back('"'); break;
            case '\\': value.push_back('\\'); break;
            case '/': value.push_back('/'); break;
            case 'b': value.push_back('\b'); break;
            case 'f': value.push_back('\f'); break;
            case 'n': value.push_back('\n'); break;
            case 'r': value.push_back('\r'); break;
            case 't': value.push_back('\t'); break;
            case 'u': {
                unsigned int codepoint = 0;
                if (!hex4(codepoint)) {
                    return false;
                }
                append_utf8(value, codepoint);
                break;
            }
            default: return false;
            }
        }
        return false;
    }

    bool number(double& value) {
        whitespace();
        if (position_ >= text_.size()) {
            return false;
        }
        const char* start = text_.c_str() + position_;
        char* end = nullptr;
        value = std::strtod(start, &end);
        if (end == start) {
            return false;
        }
        position_ = static_cast<std::size_t>(end - text_.c_str());
        return true;
    }

    bool boolean(bool& value) {
        whitespace();
        if (match("true")) {
            value = true;
            return true;
        }
        if (match("false")) {
            value = false;
            return true;
        }
        return false;
    }

    bool skip_value() {
        whitespace();
        if (position_ >= text_.size()) {
            return false;
        }
        if (text_[position_] == '"') {
            std::string ignored;
            return string(ignored);
        }
        if (text_[position_] == '{') {
            if (!consume('{')) return false;
            whitespace();
            if (consume('}')) return true;
            while (true) {
                std::string key;
                if (!string(key) || !consume(':') || !skip_value()) return false;
                if (consume('}')) return true;
                if (!consume(',')) return false;
            }
        }
        if (text_[position_] == '[') {
            if (!consume('[')) return false;
            whitespace();
            if (consume(']')) return true;
            while (true) {
                if (!skip_value()) return false;
                if (consume(']')) return true;
                if (!consume(',')) return false;
            }
        }
        if (match("true") || match("false") || match("null")) {
            return true;
        }
        double ignored = 0.0;
        return number(ignored);
    }

    bool finished() {
        whitespace();
        return position_ == text_.size();
    }

    std::size_t position() const { return position_; }

private:
    void whitespace() {
        while (position_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[position_]))) {
            ++position_;
        }
    }

    bool match(const char* literal) {
        whitespace();
        const std::size_t start = position_;
        while (*literal != '\0' && position_ < text_.size() && text_[position_] == *literal) {
            ++position_;
            ++literal;
        }
        if (*literal == '\0') {
            return true;
        }
        position_ = start;
        return false;
    }

    bool hex4(unsigned int& value) {
        value = 0;
        for (int i = 0; i < 4; ++i) {
            if (position_ >= text_.size()) return false;
            const char ch = text_[position_++];
            value <<= 4;
            if (ch >= '0' && ch <= '9') value |= static_cast<unsigned int>(ch - '0');
            else if (ch >= 'a' && ch <= 'f') value |= static_cast<unsigned int>(ch - 'a' + 10);
            else if (ch >= 'A' && ch <= 'F') value |= static_cast<unsigned int>(ch - 'A' + 10);
            else return false;
        }
        return true;
    }

    static void append_utf8(std::string& value, unsigned int codepoint) {
        if (codepoint <= 0x7f) {
            value.push_back(static_cast<char>(codepoint));
        } else if (codepoint <= 0x7ff) {
            value.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
            value.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        } else {
            value.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
            value.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
            value.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        }
    }

    const std::string& text_;
    std::size_t position_ = 0;
};

bool parse_settings(JsonCursor& cursor, Settings& settings) {
    if (!cursor.consume('{')) return false;
    if (cursor.consume('}')) return true;
    while (true) {
        std::string key;
        if (!cursor.string(key) || !cursor.consume(':')) return false;
        if (key == "auto_restore") {
            if (!cursor.boolean(settings.auto_restore)) return false;
        } else if (key == "auto_learn") {
            if (!cursor.boolean(settings.auto_learn)) return false;
        } else if (key == "recording_enabled") {
            if (!cursor.boolean(settings.recording_enabled)) return false;
        } else if (key == "bulk_change_threshold") {
            double threshold = 0.0;
            if (!cursor.number(threshold) || threshold < 1.0
                || threshold > static_cast<double>(parameter_catalog().size())) return false;
            settings.bulk_change_threshold = static_cast<unsigned int>(threshold);
        } else if (key == "stabilization_seconds") {
            if (!cursor.number(settings.stabilization_seconds)) return false;
        } else if (key == "reset_guard_seconds") {
            if (!cursor.number(settings.reset_guard_seconds)) return false;
        } else if (key == "save_debounce_seconds") {
            if (!cursor.number(settings.save_debounce_seconds)) return false;
        } else if (!cursor.skip_value()) {
            return false;
        }
        if (cursor.consume('}')) return true;
        if (!cursor.consume(',')) return false;
    }
}

bool parse_identity(JsonCursor& cursor, Identity& identity) {
    if (!cursor.consume('{')) return false;
    if (cursor.consume('}')) return true;
    while (true) {
        std::string key;
        if (!cursor.string(key) || !cursor.consume(':')) return false;
        if (key == "title") {
            if (!cursor.string(identity.title)) return false;
        } else if (key == "atc_id") {
            if (!cursor.string(identity.atc_id)) return false;
        } else if (key == "atc_model") {
            if (!cursor.string(identity.atc_model)) return false;
        } else if (key == "flight_number") {
            if (!cursor.string(identity.flight_number)) return false;
        } else if (!cursor.skip_value()) {
            return false;
        }
        if (cursor.consume('}')) return true;
        if (!cursor.consume(',')) return false;
    }
}

bool parse_values(JsonCursor& cursor, Values& values) {
    if (!cursor.consume('{')) return false;
    if (cursor.consume('}')) return true;
    while (true) {
        std::string key;
        double value = 0.0;
        if (!cursor.string(key) || !cursor.consume(':') || !cursor.number(value)) return false;
        if (find_parameter(key) != nullptr) {
            values[key] = value;
        }
        if (cursor.consume('}')) return true;
        if (!cursor.consume(',')) return false;
    }
}

bool parse_profile(JsonCursor& cursor, Profile& profile) {
    if (!cursor.consume('{')) return false;
    if (cursor.consume('}')) return true;
    while (true) {
        std::string key;
        if (!cursor.string(key) || !cursor.consume(':')) return false;
        if (key == "identity") {
            if (!parse_identity(cursor, profile.identity)) return false;
        } else if (key == "updated_utc") {
            if (!cursor.string(profile.updated_utc)) return false;
        } else if (key == "values") {
            if (!parse_values(cursor, profile.values)) return false;
        } else if (!cursor.skip_value()) {
            return false;
        }
        if (cursor.consume('}')) return true;
        if (!cursor.consume(',')) return false;
    }
}

bool parse_profiles(JsonCursor& cursor, std::map<std::string, Profile>& profiles) {
    if (!cursor.consume('{')) return false;
    if (cursor.consume('}')) return true;
    while (true) {
        std::string key;
        Profile profile;
        if (!cursor.string(key) || !cursor.consume(':') || !parse_profile(cursor, profile)) return false;
        if (!key.empty() && profile.identity.key() == key) {
            profiles[key] = std::move(profile);
        }
        if (cursor.consume('}')) return true;
        if (!cursor.consume(',')) return false;
    }
}

std::string escape_json(const std::string& value) {
    std::ostringstream out;
    for (const unsigned char ch : value) {
        switch (ch) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (ch < 0x20) {
                out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(ch)
                    << std::dec << std::setfill(' ');
            } else {
                out << static_cast<char>(ch);
            }
        }
    }
    return out.str();
}

void encode_values(std::ostringstream& out, const Values& values, int indent) {
    out << "{\n";
    std::size_t index = 0;
    for (const auto& value : values) {
        out << std::string(indent + 2, ' ') << '"' << escape_json(value.first) << "\": "
            << std::setprecision(15) << value.second;
        if (++index < values.size()) out << ',';
        out << '\n';
    }
    out << std::string(indent, ' ') << '}';
}

}  // namespace

bool decode_repository_json(const std::string& text, Repository& repository, std::string& error) {
    Repository decoded;
    JsonCursor cursor(text);
    if (!cursor.consume('{')) {
        error = "expected root object";
        return false;
    }
    if (!cursor.consume('}')) {
        while (true) {
            std::string key;
            if (!cursor.string(key) || !cursor.consume(':')) {
                error = "invalid root member at byte " + std::to_string(cursor.position());
                return false;
            }
            if (key == "schema_version") {
                double version = 0.0;
                if (!cursor.number(version)) return false;
                decoded.schema_version = static_cast<int>(version);
            } else if (key == "settings") {
                if (!parse_settings(cursor, decoded.settings)) return false;
            } else if (key == "profiles") {
                if (!parse_profiles(cursor, decoded.profiles)) return false;
            } else if (!cursor.skip_value()) {
                error = "invalid root value at byte " + std::to_string(cursor.position());
                return false;
            }
            if (cursor.consume('}')) break;
            if (!cursor.consume(',')) {
                error = "expected comma at byte " + std::to_string(cursor.position());
                return false;
            }
        }
    }
    if (!cursor.finished()) {
        error = "trailing data at byte " + std::to_string(cursor.position());
        return false;
    }
    if (decoded.schema_version != 1) {
        error = "unsupported schema_version";
        return false;
    }
    repository = std::move(decoded);
    error.clear();
    return true;
}

std::string encode_repository_json(const Repository& repository) {
    const auto& settings = repository.settings;
    std::ostringstream out;
    out << "{\n  \"schema_version\": 1,\n  \"settings\": {\n"
        << "    \"auto_restore\": " << (settings.auto_restore ? "true" : "false") << ",\n"
        << "    \"auto_learn\": " << (settings.auto_learn ? "true" : "false") << ",\n"
        << "    \"recording_enabled\": " << (settings.recording_enabled ? "true" : "false") << ",\n"
        << "    \"bulk_change_threshold\": " << settings.bulk_change_threshold << ",\n"
        << "    \"stabilization_seconds\": " << settings.stabilization_seconds << ",\n"
        << "    \"reset_guard_seconds\": " << settings.reset_guard_seconds << ",\n"
        << "    \"save_debounce_seconds\": " << settings.save_debounce_seconds << "\n"
        << "  },\n  \"profiles\": {\n";

    std::size_t profile_index = 0;
    for (const auto& item : repository.profiles) {
        const auto& profile = item.second;
        out << "    \"" << escape_json(item.first) << "\": {\n"
            << "      \"identity\": {\n"
            << "        \"title\": \"" << escape_json(profile.identity.title) << "\",\n"
            << "        \"atc_id\": \"" << escape_json(profile.identity.atc_id) << "\",\n"
            << "        \"atc_model\": \"" << escape_json(profile.identity.atc_model) << "\",\n"
            << "        \"flight_number\": \"" << escape_json(profile.identity.flight_number) << "\"\n"
            << "      },\n      \"updated_utc\": \"" << escape_json(profile.updated_utc) << "\",\n"
            << "      \"values\": ";
        encode_values(out, profile.values, 6);
        out << "\n    }";
        if (++profile_index < repository.profiles.size()) out << ',';
        out << '\n';
    }
    out << "  }\n}\n";
    return out.str();
}

}  // namespace statekeeper
