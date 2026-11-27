// validation.cpp
// Implements the validation rules described in validation.h.

#include "validation.h"

#include <ctime>

bool utf8TextLength(const std::string& text, std::size_t& length) {
    // Each UTF-8 sequence length is decided by its lead byte. The second byte
    // has a narrower valid range for some lead bytes (for example E0 must be
    // followed by A0 to BF), which rules out overlong forms and surrogates.
    std::size_t units = 0;
    std::size_t i = 0;
    while (i < text.size()) {
        unsigned char lead = static_cast<unsigned char>(text[i]);
        std::size_t size = 0;
        unsigned char secondLow = 0x80;
        unsigned char secondHigh = 0xBF;

        if (lead < 0x80) {
            size = 1;
        } else if (lead >= 0xC2 && lead <= 0xDF) {
            size = 2;
        } else if (lead == 0xE0) {
            size = 3;
            secondLow = 0xA0;  // Rules out overlong three-byte forms.
        } else if (lead >= 0xE1 && lead <= 0xEC) {
            size = 3;
        } else if (lead == 0xED) {
            size = 3;
            secondHigh = 0x9F;  // Rules out UTF-16 surrogates (D800 to DFFF).
        } else if (lead == 0xEE || lead == 0xEF) {
            size = 3;
        } else if (lead == 0xF0) {
            size = 4;
            secondLow = 0x90;  // Rules out overlong four-byte forms.
        } else if (lead >= 0xF1 && lead <= 0xF3) {
            size = 4;
        } else if (lead == 0xF4) {
            size = 4;
            secondHigh = 0x8F;  // Rules out code points above U+10FFFF.
        } else {
            // 80 to C1 can never start a character, and neither can F5 to FF.
            return false;
        }

        if (i + size > text.size()) {
            return false;  // The text ends in the middle of a character.
        }
        for (std::size_t k = 1; k < size; ++k) {
            unsigned char byte = static_cast<unsigned char>(text[i + k]);
            unsigned char low = (k == 1) ? secondLow : 0x80;
            unsigned char high = (k == 1) ? secondHigh : 0xBF;
            if (byte < low || byte > high) {
                return false;
            }
        }

        // A character above U+FFFF takes two UTF-16 code units, as in the browser.
        units += (size == 4) ? 2 : 1;
        i += size;
    }

    length = units;
    return true;
}

namespace {

// Returns true if the text contains a control character such as a line break.
// Records are stored one per line, so line breaks are not allowed.
bool hasControlCharacter(const std::string& text) {
    for (char c : text) {
        unsigned char code = static_cast<unsigned char>(c);
        if (code < 0x20 || code == 0x7F) {
            return true;
        }
    }
    return false;
}

// Checks one required text field: it must not be empty, must be valid UTF-8,
// must fit the length limit, and must be a single line. Messages use the field's display name.
void checkText(const std::string& value, const std::string& label,
               std::size_t maxLength, std::vector<std::string>& problems) {
    // Whitespace-only text counts as empty.
    if (trimText(value).empty()) {
        problems.push_back(label + " is required.");
        return;
    }
    std::size_t length = 0;
    if (!utf8TextLength(value, length)) {
        // Malformed text has no reliable length, so the length check is skipped.
        problems.push_back(label + " must be valid UTF-8 text.");
    } else if (length > maxLength) {
        problems.push_back(label + " must be " + std::to_string(maxLength) +
                           " characters or fewer.");
    }
    if (hasControlCharacter(value)) {
        problems.push_back(label + " must be a single line of text.");
    }
}

// Converts a two-digit or four-digit piece of text to a number.
// Returns false if any character is not a digit.
bool parseDigits(const std::string& text, std::size_t start, std::size_t length, int& out) {
    int value = 0;
    for (std::size_t i = start; i < start + length; ++i) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
        value = value * 10 + (text[i] - '0');
    }
    out = value;
    return true;
}

}  // namespace

bool isIsoDateFormat(const std::string& text) {
    // Expected shape: DDDD-DD-DD (10 characters, dashes in positions 4 and 7).
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') {
        return false;
    }
    int year = 0;
    int month = 0;
    int day = 0;
    return parseDigits(text, 0, 4, year) && parseDigits(text, 5, 2, month) &&
           parseDigits(text, 8, 2, day);
}

bool isRealCalendarDate(int year, int month, int day) {
    if (year < 1900 || year > 9999) {
        return false;
    }
    if (month < 1 || month > 12 || day < 1) {
        return false;
    }

    // Number of days in each month of a common year.
    static const int DAYS_IN_MONTH[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    int maxDay = DAYS_IN_MONTH[month - 1];

    // February has 29 days in a leap year. A year is a leap year if it is
    // divisible by 4, except century years, which must be divisible by 400.
    bool leap = (year % 4 == 0) && (year % 100 != 0 || year % 400 == 0);
    if (month == 2 && leap) {
        maxDay = 29;
    }
    return day <= maxDay;
}

namespace {

// Converts the current time to the server computer's local time.
// localtime_r is used instead of localtime because localtime returns a shared
// static buffer, which is unsafe when several request threads call it.
// localtime_r exists on both macOS and Linux.
std::tm currentLocalTime() {
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    return local;
}

}  // namespace

std::string todayIsoDate() {
    std::tm local = currentLocalTime();
    char buffer[11] = {0};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &local);
    return std::string(buffer);
}

std::string serverTimeZoneDescription() {
    // %Z is the zone abbreviation (for example PST or UTC), %z the offset (for example -0800).
    std::tm local = currentLocalTime();
    char buffer[64] = {0};
    std::strftime(buffer, sizeof(buffer), "%Z %z", &local);
    return std::string(buffer);
}

std::vector<std::string> validateItem(const Item& item, const std::string& todayIso) {
    std::vector<std::string> problems;

    // Required text fields and their length limits.
    checkText(item.name, "Name", MAX_NAME_LENGTH, problems);
    checkText(item.description, "Description", MAX_DESCRIPTION_LENGTH, problems);
    checkText(item.location, "Location", MAX_LOCATION_LENGTH, problems);
    checkText(item.contact, "Contact information", MAX_CONTACT_LENGTH, problems);

    // Category must be one of the fixed allowed values.
    if (item.category.empty()) {
        problems.push_back("Category is required.");
    } else if (!isValidCategory(item.category)) {
        problems.push_back("Category must be one of the listed categories.");
    }

    // Date rules: required, YYYY-MM-DD format, a real calendar date, and not
    // in the future. Each problem gets its own message.
    if (item.date.empty()) {
        problems.push_back("Date is required.");
    } else if (!isIsoDateFormat(item.date)) {
        problems.push_back("Date must use the format YYYY-MM-DD.");
    } else {
        int year = 0;
        int month = 0;
        int day = 0;
        parseDigits(item.date, 0, 4, year);
        parseDigits(item.date, 5, 2, month);
        parseDigits(item.date, 8, 2, day);

        if (!isRealCalendarDate(year, month, day)) {
            problems.push_back("Date " + item.date + " is not a real calendar date.");
        } else if (!todayIso.empty() && item.date > todayIso) {
            // YYYY-MM-DD text sorts the same way as the dates it stands for,
            // so a plain string comparison is enough here.
            problems.push_back("Date cannot be in the future.");
        }
    }

    // Type must be exactly "Lost" or "Found".
    if (!isValidType(item.type)) {
        problems.push_back("Type must be either Lost or Found.");
    }

    // Status must be one of the supported values.
    if (!isValidStatus(item.status)) {
        problems.push_back("Status must be Active, Returned, or Closed.");
    }

    return problems;
}
