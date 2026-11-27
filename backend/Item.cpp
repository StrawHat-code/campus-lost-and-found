// Item.cpp
// Helper functions for the Item structure.

#include "Item.h"

#include <cctype>

// Fixed category list. A report must use one of these values, so that
// category filters always give consistent results.
const std::vector<std::string> ALLOWED_CATEGORIES = {
    "Electronics", "Keys",    "Wallet", "Bag",          "Clothing",
    "Books and Notes", "ID Card", "Water Bottle", "Other"};

bool isValidType(const std::string& type) {
    return type == TYPE_LOST || type == TYPE_FOUND;
}

bool isValidStatus(const std::string& status) {
    return status == STATUS_ACTIVE || status == STATUS_RETURNED ||
           status == STATUS_CLOSED;
}

bool isValidCategory(const std::string& category) {
    for (const std::string& allowed : ALLOWED_CATEGORIES) {
        if (allowed == category) {
            return true;
        }
    }
    return false;
}

std::string trimText(const std::string& text) {
    std::size_t start = 0;
    std::size_t end = text.size();

    while (start < end && std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(start, end - start);
}

namespace {

// Lowercase form of one Cyrillic code point. Returns the code point unchanged if it is not
// in the supported set.
unsigned int lowerCyrillic(unsigned int codePoint) {
    // Ѐ to Џ (U+0400 to U+040F), which includes Ё (U+0401) and Ў (U+040E).
    if (codePoint >= 0x0400 && codePoint <= 0x040F) {
        return codePoint + 0x50;
    }
    // А to Я (U+0410 to U+042F), the Russian capital letters.
    if (codePoint >= 0x0410 && codePoint <= 0x042F) {
        return codePoint + 0x20;
    }
    // Uzbek Cyrillic capitals: Ғ (U+0492), Қ (U+049A) and Ҳ (U+04B2). Each lowercase letter is
    // the next code point.
    if (codePoint == 0x0492 || codePoint == 0x049A || codePoint == 0x04B2) {
        return codePoint + 1;
    }
    return codePoint;
}

// True if the byte is a UTF-8 continuation byte (10xxxxxx), which never starts a character.
bool isContinuationByte(char c) {
    return (static_cast<unsigned char>(c) & 0xC0) == 0x80;
}

}  // namespace

std::string foldCase(const std::string& text) {
    std::string folded;
    folded.reserve(text.size());

    std::size_t i = 0;
    while (i < text.size()) {
        unsigned char lead = static_cast<unsigned char>(text[i]);

        // ASCII letters: the same rule as before, so English search is unchanged.
        if (lead < 0x80) {
            folded += static_cast<char>(std::tolower(lead));
            ++i;
            continue;
        }

        // Two-byte UTF-8 characters (U+0080 to U+07FF) start with 110xxxxx, and Cyrillic
        // falls in this range. Anything that is not a well-formed pair is copied unchanged.
        bool twoByte = (lead & 0xE0) == 0xC0 && i + 1 < text.size() &&
                       isContinuationByte(text[i + 1]);
        if (twoByte) {
            unsigned int codePoint = ((lead & 0x1Fu) << 6) |
                                     (static_cast<unsigned char>(text[i + 1]) & 0x3Fu);
            unsigned int lower = lowerCyrillic(codePoint);
            if (lower != codePoint) {
                folded += static_cast<char>(0xC0 | (lower >> 6));
                folded += static_cast<char>(0x80 | (lower & 0x3F));
            } else {
                folded += text[i];
                folded += text[i + 1];
            }
            i += 2;
            continue;
        }

        // Any other byte (other scripts, stray continuation bytes, invalid UTF-8) is copied as is.
        folded += text[i];
        ++i;
    }
    return folded;
}

bool containsIgnoreCase(const std::string& haystack, const std::string& needle) {
    std::string foldedHaystack = foldCase(haystack);
    std::string foldedNeedle = foldCase(needle);
    if (foldedNeedle.empty()) {
        return true;
    }

    // Find each occurrence. Accept it only if it starts and ends on a character boundary,
    // so a match cannot begin or end in the middle of a multi-byte character.
    std::size_t position = foldedHaystack.find(foldedNeedle);
    while (position != std::string::npos) {
        std::size_t end = position + foldedNeedle.size();
        bool startsOnBoundary =
            position == 0 || !isContinuationByte(foldedHaystack[position]);
        bool endsOnBoundary =
            end >= foldedHaystack.size() || !isContinuationByte(foldedHaystack[end]);
        if (startsOnBoundary && endsOnBoundary) {
            return true;
        }
        position = foldedHaystack.find(foldedNeedle, position + 1);
    }
    return false;
}
