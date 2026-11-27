// Item.h
// The core data structure of the Campus Lost & Found backend.
// One Item is one lost-or-found report.

#ifndef CAMPUS_LOST_FOUND_ITEM_H
#define CAMPUS_LOST_FOUND_ITEM_H

#include <string>
#include <vector>

// The struct that stores one report.
struct Item {
    int id = 0;             // Unique number, assigned by the backend (1, 2, 3, ...).
    std::string name;       // Short name, e.g. "Black wallet".
    std::string category;   // One of the values in ALLOWED_CATEGORIES.
    std::string description; // Extra details that help identify the item.
    std::string location;   // Where it was last seen (lost) or found.
    std::string date;       // Date in YYYY-MM-DD format.
    std::string type;       // "Lost" or "Found".
    std::string status;     // "Active", "Returned", or "Closed".
    std::string contact;    // How the owner or finder can be reached.
};

// Maximum number of records the fixed-size array can hold (PRD suggestion).
const int MAX_ITEMS = 100;

// Allowed values. Kept in one place so validation, filtering, and the
// frontend all agree.
const std::string TYPE_LOST = "Lost";
const std::string TYPE_FOUND = "Found";
const std::string STATUS_ACTIVE = "Active";
const std::string STATUS_RETURNED = "Returned";
const std::string STATUS_CLOSED = "Closed";

// The category values a report may use.
extern const std::vector<std::string> ALLOWED_CATEGORIES;

// Helper checks. Each returns true when the text is one of the allowed values.
bool isValidType(const std::string& type);
bool isValidStatus(const std::string& status);
bool isValidCategory(const std::string& category);

// Removes spaces, tabs, and line breaks from both ends of a string.
std::string trimText(const std::string& text);

// Converts text to a form where upper and lower case letters are equal, for comparison only.
// Lowercases ASCII letters (A-Z), the Russian letters А-Я and Ё, and the Uzbek Cyrillic
// letters Ў, Ғ, Қ and Ҳ. All other bytes, including other UTF-8 characters and invalid
// UTF-8, are copied unchanged. The result is not meant to be shown to users.
std::string foldCase(const std::string& text);

// Returns true if haystack contains needle, ignoring upper/lower case as described for foldCase.
// Matches start and end on whole UTF-8 characters. An empty needle always matches.
bool containsIgnoreCase(const std::string& haystack, const std::string& needle);

#endif  // CAMPUS_LOST_FOUND_ITEM_H
