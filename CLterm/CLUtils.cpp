#include "CLUtils.h"

#include <algorithm>
#include <cctype>

#include <fstream>
#include <format>

#include <chrono>
#include <ctime>

namespace tui {


std::string formatFileTime(std::filesystem::file_time_type ftime, bool compact) {
    using namespace std::chrono;

    // Конвертируем file_time_type в system_clock::time_point (C++20)
    auto sctp = time_point_cast<system_clock::duration>(
        ftime - std::filesystem::file_time_type::clock::now() + system_clock::now()
    );
    std::time_t tt = system_clock::to_time_t(sctp);

    std::tm tm_file{};
    if (localtime_r(&tt, &tm_file) == nullptr) {
        return "---- --:--";
    }

    if (!compact) {
        return std::format("{:02}.{:02}.{:04} {:02}:{:02}:{:02}",
            tm_file.tm_mday,
            tm_file.tm_mon + 1,
            tm_file.tm_year + 1900,
            tm_file.tm_hour,
            tm_file.tm_min,
            tm_file.tm_sec);
    }

    // Узнаём текущий год для компактного вывода в колонке
    std::time_t now_tt = system_clock::to_time_t(system_clock::now());
    std::tm tm_now{};
    localtime_r(&now_tt, &tm_now);

    if (tm_file.tm_year == tm_now.tm_year) {
        return std::format("{:02}.{:02} {:02}:{:02}",
            tm_file.tm_mday,
            tm_file.tm_mon + 1,
            tm_file.tm_hour,
            tm_file.tm_min);
    }

    return std::format("{:02}.{:02}.{:04}",
        tm_file.tm_mday,
        tm_file.tm_mon + 1,
        tm_file.tm_year + 1900);
}

size_t utf8CharBytes(unsigned char lead) {
    if ((lead & 0x80) == 0) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    if ((lead & 0xF8) == 0xF0) return 4;
    return 1;
}

size_t utf8Length(std::string_view s) {
    size_t len = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) {
            ++len;
        }
    }
    return len;
}

int byteOffsetToUtf8Col(std::string_view line, size_t byte_pos) {
    int col = 1;
    size_t limit = std::min(byte_pos, line.size());
    for (size_t i = 0; i < limit; ++i) {
        if ((static_cast<unsigned char>(line[i]) & 0xC0) != 0x80) {
            ++col;
        }
    }
    return col;
}

std::string utf8PadOrTruncate(std::string_view s, size_t target_width, bool show_ellipsis) {
    if (target_width == 0) {
        return {};
    }

    const size_t total_chars = utf8Length(s);
    std::string result;
    result.reserve(s.size());

    size_t chars = 0;
    size_t i = 0;
    while (i < s.size() && chars < target_width) {
        size_t cb = utf8CharBytes(static_cast<unsigned char>(s[i]));
        if (i + cb > s.size()) {
            break;
        }

        if (show_ellipsis && chars == target_width - 1 && total_chars > target_width) {
            result += '~';
            ++chars;
            break;
        }

        result.append(s.substr(i, cb));
        i += cb;
        ++chars;
    }

    if (chars < target_width) {
        result.append(target_width - chars, ' ');
    }
    return result;
}

std::string toLowerUtf8(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(std::tolower(c)));
            ++i;
        } else if (i + 1 < s.size() && c == 0xD0) {
            unsigned char c2 = static_cast<unsigned char>(s[i + 1]);
            if (c2 >= 0x90 && c2 <= 0x9F) { // А-П -> а-п
                out.push_back(static_cast<char>(0xD0));
                out.push_back(static_cast<char>(c2 + 0x20));
            } else if (c2 >= 0xA0 && c2 <= 0xAF) { // Р-Я -> р-я
                out.push_back(static_cast<char>(0xD1));
                out.push_back(static_cast<char>(c2 - 0x20));
            } else if (c2 == 0x81) { // Ё -> ё
                out.push_back(static_cast<char>(0xD1));
                out.push_back(static_cast<char>(0x91));
            } else {
                out.push_back(static_cast<char>(c));
                out.push_back(static_cast<char>(c2));
            }
            i += 2;
        } else {
            out.push_back(static_cast<char>(c));
            ++i;
        }
    }
    return out;
}

std::string utf8Fit(std::string_view s, size_t width) {
    if (width == 0) return {};
    std::string out;
    size_t chars = 0;
    size_t i = 0;
    while (i < s.size() && chars < width) {
        size_t cb = utf8CharBytes(static_cast<unsigned char>(s[i]));
        if (i + cb > s.size()) break;
        out.append(s.substr(i, cb));
        i += cb;
        ++chars;
    }
    if (chars < width) {
        out.append(width - chars, ' ');
    }
    return out;
}

size_t utf8Len(std::string_view s)
{
    size_t len = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) ++len;
    }
    return len;
}


std::string trimLeft(std::string_view s) {
    size_t pos = s.find_first_not_of(" \t\r");
    if (pos == std::string_view::npos) {
        return {};
    }
    return std::string(s.substr(pos));
}

uint64_t packRawKey(const char* buf, int len) {
    uint64_t key = 0;
    int count = std::min(len, 8);
    for (int i = 0; i < count; ++i) {
        key = (key << 8) | static_cast<uint8_t>(buf[i]);
    }
    return key;
}

bool isPrintableInput(const char* raw_buf, int raw_len) {
    if (!raw_buf || raw_len <= 0) {
        return false;
    }
    unsigned char first_byte = static_cast<unsigned char>(raw_buf[0]);
    bool is_printable_ascii = (raw_len == 1 && first_byte >= 32 && first_byte != 0x7F);
    bool is_utf8_char       = (raw_len > 1 && first_byte >= 0xC0);
    return is_printable_ascii || is_utf8_char;
}



std::string rawKeyToHex(const char* raw_buf, int raw_len)
{
    if (!raw_buf || raw_len <= 0) {
        return "<empty>";
    }

    std::string out;
    uint64_t packed = 0;
    int pack_count = std::min(raw_len, 8);

    for (int i = 0; i < raw_len; ++i) {
        uint8_t byte = static_cast<uint8_t>(raw_buf[i]);
        if (i > 0) {
            out += ' ';
        }
        out += std::format("{:02X}", byte);

        if (i < pack_count) {
            packed = (packed << 8) | byte;
        }
    }

    out += std::format(" (0x{:X}ULL)", packed);
    return out;
}

std::string formatFileSize(uintmax_t bytes, bool si_units) {
    const uintmax_t step = si_units ? 1000 : 1024;
    constexpr const char* units[] = {"B", "K", "M", "G", "T", "P"};

    if (bytes < step) {
        return std::to_string(bytes) + " B";
    }

    double val = static_cast<double>(bytes);
    size_t unit_idx = 0;
    while (val >= static_cast<double>(step) && unit_idx < 5) {
        val /= static_cast<double>(step);
        ++unit_idx;
    }

    // Для значений < 10 показываем один знак после запятой (например, 1.5 M), иначе целое (42 M)
    if (val < 10.0) {
        return std::format("{:.1f} {}", val, units[unit_idx]);
    }
    return std::format("{:.0f} {}", val, units[unit_idx]);
}


bool isBinaryFile(std::ifstream& file)
{
    char probe[1024];
    file.read(probe, sizeof(probe));
    std::streamsize n = file.gcount();
    file.clear();
    file.seekg(0, std::ios::beg);

    for (std::streamsize i = 0; i < n; ++i) {
        if (probe[i] == '\0') {
            return true;
        }
    }
    return false;
}


} // namespace tui


